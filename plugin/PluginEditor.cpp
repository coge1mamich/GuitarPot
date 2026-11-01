#include "plugin/PluginEditor.h"

#include "plugin/PluginProcessor.h"

namespace potlab {

PotLabEditor::PotLabEditor(PotLabProcessor& p) : GenericAudioProcessorEditor(p) { setSize(500, 700); }

}  // namespace potlab
