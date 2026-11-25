#include "plugin/gui/Help.h"

#include <map>
#include <vector>

#include <PotLabHelpData.h>

namespace potlab::gui::help {

namespace {
using Row = std::map<juce::String, juce::String>;   // column name -> cell

struct Table {
    std::map<juce::String, Row> rows;   // by key
    juce::String language = "ja";
};

// RFC 4180: quoted cells may hold commas, doubled quotes and line breaks; lines end in LF or CRLF; a leading BOM is skipped.
std::vector<std::vector<juce::String>> parseCsv(const juce::String& csv) {
    std::vector<std::vector<juce::String>> records;
    std::vector<juce::String> record;
    juce::String cell;
    bool quoted = false, any = false;
    auto text = csv.getCharPointer();
    if (!text.isEmpty() && *text == 0xfeff) ++text;
    for (; !text.isEmpty(); ++text) {
        const auto c = *text;
        if (quoted) {
            if (c == '"') {
                auto next = text;
                if (!(++next).isEmpty() && *next == '"') { cell += '"'; ++text; }
                else quoted = false;
            } else cell += c;
        } else if (c == '"') { quoted = true; any = true; }
        else if (c == ',') { record.push_back(cell); cell.clear(); any = true; }
        else if (c == '\n' || c == '\r') {
            if (c == '\r') { auto next = text; if (!(++next).isEmpty() && *next == '\n') ++text; }
            if (any || cell.isNotEmpty()) { record.push_back(cell); records.push_back(record); }
            record.clear(); cell.clear(); any = false;
        } else cell += c;
    }
    if (any || cell.isNotEmpty()) { record.push_back(cell); records.push_back(record); }
    return records;
}

Table& table() {
    static Table t = [] {
        Table result;
        const auto records = parseCsv(juce::String::fromUTF8(BinaryData::help_csv, BinaryData::help_csvSize));
        if (records.empty()) return result;
        const auto& header = records.front();
        for (std::size_t r = 1; r < records.size(); ++r) {
            Row row;
            for (std::size_t c = 0; c < header.size() && c < records[r].size(); ++c) row[header[c]] = records[r][c];
            if (row["key"].isNotEmpty()) result.rows[row["key"]] = row;
        }
        return result;
    }();
    return t;
}

struct ParamKey {
    std::string_view id;
    const char* key;
};
constexpr ParamKey kParamKeys[] {
    { "puFrontL", "gear.puL" }, { "puMiddleL", "gear.puL" }, { "puRearL", "gear.puL" },
    { "puFrontR", "gear.puR" }, { "puMiddleR", "gear.puR" }, { "puRearR", "gear.puR" },
    { "puFrontCp", "gear.puCp" }, { "puMiddleCp", "gear.puCp" }, { "puRearCp", "gear.puCp" },
    { "inputZ", "gear.inputZ" }, { "tone1CapDev", "gear.tone1CapDev" }, { "circuitColor", "gear.circuitColor" }, { "circuit", "gear.circuit" },
    { "volPotValue", "gear.volPotValue" }, { "volPotTaper", "gear.volPotTaper" },
    { "tonePotValue", "gear.tonePotValue" }, { "tonePotTaper", "gear.tonePotTaper" },
    { "tone1CapValue", "gear.tone1CapValue" }, { "tone1CapType", "gear.tone1CapType" },
    { "tbOn", "gear.tbOn" }, { "tbType", "gear.tbType" }, { "tbCap", "gear.tbCap" }, { "tbRes", "gear.tbRes" },
};
}  // namespace

juce::String text(const juce::String& key) {
    auto& t = table();
    const auto it = t.rows.find(key);
    if (it == t.rows.end()) return {};
    const auto lang = it->second.find(t.language);
    if (lang != it->second.end() && lang->second.isNotEmpty()) return lang->second;
    const auto ja = it->second.find("ja");
    return ja != it->second.end() ? ja->second : juce::String();
}

void setLanguage(const juce::String& code) {
    auto& t = table();
    t.language = (code == "en" || code == "zh") ? code : "ja";
}

juce::StringArray allKeys() {
    juce::StringArray keys;
    for (const auto& [key, row] : table().rows) keys.add(key);
    return keys;
}

const char* forParam(std::string_view id) {
    for (const auto& e : kParamKeys)
        if (e.id == id) return e.key;
    return nullptr;
}

}  // namespace potlab::gui::help
