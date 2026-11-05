#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "circuit/Network.h"
#include "circuit/ParamMapping.h"

using namespace potlab::circuit;

namespace {

// The recording-side values of the old ratio model. The plugin no longer has them; the golden files were simulated
// as virtual / recording, so the test rebuilds that recording circuit here.
struct LegacyRec {
    int recVolPot = 0, recTonePot = 0, recToneCap = 2;
    float recCableLen = 3.0f;
    int recInputZ = 1;
    float recInputZCustom = 1e6f;
};

double legacyInputZ(const LegacyRec& r) {
    static constexpr double kZ[] { 500e3, 1e6, 2.2e6 };
    return r.recInputZ == 3 ? static_cast<double>(r.recInputZCustom) : kZ[std::clamp(r.recInputZ, 0, 2)];
}

CircuitSettings legacyRecording(const UserParams& u, const LegacyRec& r) {
    CircuitSettings s = makeVirtual(u, {});
    s.volPotR = kPotValues[static_cast<std::size_t>(std::clamp(r.recVolPot, 0, 2))];
    s.tonePotR = kPotValues[static_cast<std::size_t>(std::clamp(r.recTonePot, 0, 2))];
    s.volTaperA = true;
    s.toneTaperA = true;
    s.volume = 10;
    s.tone1 = 10;
    s.volBypass = s.toneBypass = false;
    s.cap1 = makeCap(kCapValues[static_cast<std::size_t>(std::clamp(r.recToneCap, 0, 6))], CapType::Ceramic, 0.0);
    s.presetTone = -1.0;
    s.tb = TrebleBleed::None;
    s.cableMeters = r.recCableLen;
    s.rIn = legacyInputZ(r);
    return s;
}

using Setter = std::function<void(UserParams&, LegacyRec&, const std::string&)>;

const std::map<std::string, Setter>& setters() {
    static const std::map<std::string, Setter> m = [] {
        std::map<std::string, Setter> s;
#define U_FLOAT(f) s[#f] = [](UserParams& u, LegacyRec&, const std::string& v) { u.f = std::stof(v); }
#define U_INT(f) s[#f] = [](UserParams& u, LegacyRec&, const std::string& v) { u.f = std::stoi(v); }
#define R_FLOAT(f) s[#f] = [](UserParams&, LegacyRec& r, const std::string& v) { r.f = std::stof(v); }
#define R_INT(f) s[#f] = [](UserParams&, LegacyRec& r, const std::string& v) { r.f = std::stoi(v); }
        U_FLOAT(volume); U_FLOAT(tone1);
        U_FLOAT(cap1Dev);
        U_FLOAT(tbCap); U_FLOAT(tbRes); U_FLOAT(cableLen);
        U_INT(position); U_INT(volPot); U_INT(tonePot);
        U_INT(volTaper); U_INT(toneTaper);
        U_INT(cap1Value); U_INT(cap1Type); U_INT(tbType);
        R_INT(recVolPot); R_INT(recTonePot); R_INT(recToneCap); R_FLOAT(recCableLen);
        R_INT(recInputZ); R_FLOAT(recInputZCustom);
#undef U_FLOAT
#undef U_INT
#undef R_FLOAT
#undef R_INT
        return s;
    }();
    return m;
}

// Keys of the old two-branch tone table. The plugin no longer has these parameters; they are only read here, to tell
// which of the old files still describe the single master tone.
bool isLegacyKey(const std::string& k) {
    return k == "tone2" || k == "toneWiring" || k == "cap2Value" || k == "cap2Type" || k == "cap2Dev";
}

struct Golden {
    UserParams user;
    std::map<std::string, double> legacy;
    LegacyRec rec;
    std::vector<std::string> unknownKeys;
    struct Row { double hz, magDb, phaseDeg; };
    std::vector<Row> rows;
};

Golden load(const std::filesystem::path& path) {
    Golden g;
    std::ifstream in(path);
    std::string line;
    std::getline(in, line);
    REQUIRE(line.rfind("# ", 0) == 0);
    std::istringstream hdr(line.substr(2));
    std::string tok;
    while (hdr >> tok) {
        const auto eq = tok.find('=');
        const std::string key = tok.substr(0, eq);
        const auto it = setters().find(key);
        if (eq != std::string::npos && isLegacyKey(key)) g.legacy[key] = std::stod(tok.substr(eq + 1));
        else if (eq == std::string::npos || it == setters().end()) g.unknownKeys.push_back(tok);
        else it->second(g.user, g.rec, tok.substr(eq + 1));
    }
    std::getline(in, line);   // column titles
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        Golden::Row r{};
        char c1, c2;
        std::istringstream ss(line);
        ss >> r.hz >> c1 >> r.magDb >> c2 >> r.phaseDeg;
        g.rows.push_back(r);
    }
    return g;
}

// The golden CSVs were simulated with the old per-position tone table (two tone branches, Vintage / Modern wiring).
// Until they are regenerated with ngspice (tools/spice/gen_golden.py now emits the single master tone), only files
// whose old topology is one tone branch that equals the master tone -- on both the virtual and the recording side --
// still describe the current circuit.
bool oldTopologyIsSingleMasterTone(const Golden& g, bool virtualSide) {
    auto legacy = [&](const char* k, double def) { const auto it = g.legacy.find(k); return it == g.legacy.end() ? def : it->second; };
    const bool modern = virtualSide && legacy("toneWiring", 0) == 1;   // the recording was always Vintage
    bool t1 = false, t2 = false;
    switch (g.user.position) {
        case 1: t2 = modern; break;
        case 2: case 3: t2 = true; break;
        case 4: t1 = t2 = true; break;
        default: t1 = true; break;
    }
    if (t1 == t2) return false;
    if (t1) return true;
    if (!virtualSide) return true;   // the recording had tone2 = tone1 = 10 and cap2 = cap1
    return legacy("tone2", 10) == g.user.tone1 && legacy("cap2Value", 2) == g.user.cap1Value &&
           legacy("cap2Type", 0) == g.user.cap1Type && legacy("cap2Dev", 0) == g.user.cap1Dev;
}

}  // namespace

TEST_CASE("analog ratio matches ngspice golden data") {
    std::vector<std::filesystem::path> files;
    for (const auto& e : std::filesystem::directory_iterator(POTLAB_GOLDEN_DIR))
        if (e.path().extension() == ".csv") files.push_back(e.path());
    std::sort(files.begin(), files.end());
    REQUIRE(files.size() == 54);
    int checked = 0;

    for (const auto& f : files) {
        INFO("file: " << f.filename().string());
        const Golden g = load(f);
        REQUIRE(g.unknownKeys.empty());
        REQUIRE(g.rows.size() == 61);
        const bool nonIdentity = std::any_of(g.rows.begin(), g.rows.end(),
            [](const Golden::Row& r) { return std::abs(r.magDb) > 0.05; });
        REQUIRE(nonIdentity);   // a vacuous (identity) config would test nothing
        auto virt = makeVirtual(g.user, {});
        virt.rIn = legacyInputZ(g.rec);   // the old model shared the interface input between both sides
        const auto rec = legacyRecording(g.user, g.rec);
        if (!oldTopologyIsSingleMasterTone(g, true) || !oldTopologyIsSingleMasterTone(g, false)) continue;   // stale, see above
        ++checked;
        const auto virtH = makeRatio(virt);
        const auto recH = makeRatio(rec);
        for (const auto& row : g.rows) {
            if (row.magDb <= -60.0) continue;
            INFO("hz: " << row.hz);
            const auto h = evalRatio(virtH, row.hz) / evalRatio(recH, row.hz);
            const double db = 20.0 * std::log10(std::abs(h));
            const double deg = std::arg(h) * 180.0 / 3.14159265358979323846;
            double dp = std::fmod(deg - row.phaseDeg, 360.0);
            if (dp > 180.0) dp -= 360.0;
            if (dp < -180.0) dp += 360.0;
            INFO("cpp dB " << db << " spice dB " << row.magDb << "; cpp deg " << deg
                           << " spice deg " << row.phaseDeg);
            REQUIRE(std::abs(db - row.magDb) <= 0.1);
            REQUIRE(std::abs(dp) <= 1.0);
        }
    }
    REQUIRE(checked >= 10);
}
