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

using Setter = std::function<void(UserParams&, RecordingParams&, const std::string&)>;

const std::map<std::string, Setter>& setters() {
    static const std::map<std::string, Setter> m = [] {
        std::map<std::string, Setter> s;
#define U_FLOAT(f) s[#f] = [](UserParams& u, RecordingParams&, const std::string& v) { u.f = std::stof(v); }
#define U_INT(f) s[#f] = [](UserParams& u, RecordingParams&, const std::string& v) { u.f = std::stoi(v); }
#define R_FLOAT(f) s[#f] = [](UserParams&, RecordingParams& r, const std::string& v) { r.f = std::stof(v); }
#define R_INT(f) s[#f] = [](UserParams&, RecordingParams& r, const std::string& v) { r.f = std::stoi(v); }
        U_FLOAT(volume); U_FLOAT(tone1); U_FLOAT(tone2);
        U_FLOAT(cap1Dev); U_FLOAT(cap2Dev);
        U_FLOAT(tbCap); U_FLOAT(tbRes); U_FLOAT(cableLen);
        U_INT(position); U_INT(toneWiring); U_INT(volPot); U_INT(tonePot);
        U_INT(volTaper); U_INT(toneTaper);
        U_INT(cap1Value); U_INT(cap2Value); U_INT(cap1Type); U_INT(cap2Type); U_INT(tbType);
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

struct Golden {
    UserParams user;
    RecordingParams rec;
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
        if (eq == std::string::npos || it == setters().end()) g.unknownKeys.push_back(tok);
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

// The golden CSVs were simulated with the old per-position tone table. Until they are regenerated with ngspice
// (tools/spice/gen_golden.py now emits the single master tone), only files whose old topology is one tone branch
// that equals the master tone -- on both the virtual and the recording side -- still describe the current circuit.
bool oldTopologyIsSingleMasterTone(const CircuitSettings& s) {
    bool t1 = false, t2 = false;
    switch (s.position) {
        case 1: t2 = s.toneWiring == ToneWiring::Modern; break;
        case 2: case 3: t2 = true; break;
        case 4: t1 = t2 = true; break;
        default: t1 = true; break;
    }
    if (t1 == t2) return false;
    if (t1) return true;
    return s.tone2 == s.tone1 && s.cap2.C == s.cap1.C && s.cap2.esr == s.cap1.esr;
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
        const auto virt = makeVirtual(g.user, g.rec);
        const auto rec = makeRecording(g.user, g.rec);
        if (!oldTopologyIsSingleMasterTone(virt) || !oldTopologyIsSingleMasterTone(rec)) continue;   // stale, see above
        ++checked;
        const auto ratio = makeRatio(virt, rec);
        for (const auto& row : g.rows) {
            if (row.magDb <= -60.0) continue;
            INFO("hz: " << row.hz);
            const auto h = evalRatio(ratio, row.hz);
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
