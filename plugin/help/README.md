# Hover help texts

`help.csv` holds every hover-help text of the plugin (UTF-8 with BOM, so Excel / Numbers / Google Sheets open it correctly).

| column | meaning |
|---|---|
| `key` | what the code refers to (do not change) |
| `場所` | where the mouse has to be to see it (for translators) |
| `ja` / `en` / `zh` | the text per language; an empty cell falls back to Japanese |

The file is embedded into the plugin at build time (`juce_add_binary_data`), so editing a cell and rebuilding is all it takes.
To add a language, add a column named with its code and add the code to `help::setLanguage` in `plugin/gui/Help.cpp`.
Cells may contain commas and line breaks if quoted (spreadsheets do that automatically).
