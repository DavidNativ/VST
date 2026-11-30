// Standalone de RandGuitar : application JUCE habituelle + option --snapshot <dossier>
#include "GuitarEditor.h"

#if JucePlugin_Build_Standalone && JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP
 #include "../Shared/RandUI/RandStandalone.h"

juce::JUCEApplicationBase* juce_CreateApplication();
juce::JUCEApplicationBase* juce_CreateApplication()
{
    return new randui::StandaloneApp<RandGuitarEditor> ({ "d_seed", "g_seed" }, { "" });
}
#endif
