// Application Standalone de la gamme Rand : celle de JUCE (StandaloneFilterWindow), plus l'option
//   --snapshot <dossier>
// qui écrit, sans ouvrir de fenêtre ni de périphérique audio, une capture PNG @2x de chaque page dans chaque
// apparence (sobre et psy), graine 427, puis quitte. À inclure dans un seul .cpp par plugin, compilé avec
// JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1 (voir CMakeLists.txt).
#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/detail/juce_PluginUtilities.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#include <cstdio>

namespace randui
{
// Editor : doit offrir showPage (int), snapshot (bool psy, float scale) ; seedIds : paramètres de graine à fixer à 427
template <typename Editor>
class StandaloneApp final : public juce::JUCEApplication
{
public:
    StandaloneApp (juce::StringArray seedIdsIn, juce::StringArray pageNamesIn) : seedIds (seedIdsIn), pageNames (pageNamesIn)
    {
        juce::PropertiesFile::Options o;
        o.applicationName = juce::CharPointer_UTF8 (JucePlugin_Name);
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        o.folderName = "~/.config";
       #endif
        props.setStorageParameters (o);
    }
    const juce::String getApplicationName() override { return juce::CharPointer_UTF8 (JucePlugin_Name); }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override { return true; }
    void anotherInstanceStarted (const juce::String&) override {}

    void initialise (const juce::String& cmd) override
    {
        const auto args = juce::StringArray::fromTokens (cmd, true);
        const int i = args.indexOf ("--snapshot");
        if (i >= 0)
        {
            const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (args[i + 1].unquoted());
            setApplicationReturnValue (snapshots (dir) ? 0 : 1);
            quit();
            return;
        }
        if (juce::Desktop::getInstance().getDisplays().displays.isEmpty())
        {
            holder = makeHolder();
            return;
        }
        window = std::make_unique<juce::StandaloneFilterWindow> (
            getApplicationName(), juce::LookAndFeel::getDefaultLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId),
            makeHolder());
        window->setVisible (true);
    }
    void shutdown() override
    {
        holder = nullptr;
        window = nullptr;
        props.saveIfNeeded();
    }
    void systemRequestedQuit() override
    {
        if (holder != nullptr) holder->savePluginState();
        if (window != nullptr) window->pluginHolder->savePluginState();
        quit();
    }

private:
    std::unique_ptr<juce::StandalonePluginHolder> makeHolder()
    {
        return std::make_unique<juce::StandalonePluginHolder> (props.getUserSettings(), false, juce::String{}, nullptr,
                                                               juce::Array<juce::StandalonePluginHolder::PluginInOuts>{}, false);
    }

    // captures : <plugin>_<sobre|psy>[_<page>]@2x.png
    bool snapshots (const juce::File& dir)
    {
        if (! dir.createDirectory()) return false;
        std::unique_ptr<juce::AudioProcessor> proc (juce::createPluginFilterOfType (juce::AudioProcessor::wrapperType_Standalone));
        if (proc == nullptr) return false;
        for (auto& sid : seedIds)
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (findParam (*proc, sid)))
                p->setValueNotifyingHost (p->convertTo0to1 (427.0f));
        // pré-roulement : 4,5 s de guitare de synthèse, pour que les écrans aient quelque chose à montrer
        {
            const double fs = 48000.0;
            const int nin = proc->getTotalNumInputChannels(), nout = proc->getTotalNumOutputChannels();
            proc->setPlayConfigDetails (nin, nout, fs, 512);
            proc->prepareToPlay (fs, 512);
            juce::AudioBuffer<float> buf (juce::jmax (2, juce::jmax (nin, nout)), 512);
            juce::MidiBuffer midi;
            static const double f[] = { 110.0, 146.83, 196.0, 246.94, 329.63, 196.0 };
            for (int pos = 0; pos < (int) (4.5 * fs); pos += 512)
            {
                buf.clear();
                for (int i = 0; i < 512; ++i)
                {
                    const int n = pos + i, len = (int) (0.5 * fs), k = (n / len) % 6;
                    const double t = (n % len) / fs, ph = std::fmod (t * f[k], 1.0);
                    const float x = (float) (0.3 * std::exp (-t * 4.0) * (2.0 * ph - 1.0));
                    for (int c = 0; c < nin; ++c) buf.setSample (c, i, x);
                }
                midi.clear();
                proc->processBlock (buf, midi);
            }
        }
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
        auto* e = dynamic_cast<Editor*> (ed.get());
        if (e == nullptr) return false;
        bool ok = true;
        const auto base = juce::String (JucePlugin_Name).removeCharacters (" ").toLowerCase();
        for (int psy = 0; psy < 2; ++psy)
            for (int pg = 0; pg < pageNames.size(); ++pg)
            {
                e->showPage (pg);
                const auto img = e->snapshot (psy == 1, 2.0f);
                const auto name = base + (psy ? "_psy" : "_sobre") + (pageNames[pg].isEmpty() ? juce::String() : "_" + pageNames[pg]) + "@2x.png";
                juce::File f = dir.getChildFile (name);
                f.deleteFile();
                juce::FileOutputStream os (f);
                ok = ok && os.openedOk() && juce::PNGImageFormat().writeImageToStream (img, os);
                std::printf ("%s %dx%d\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
            }
        e->showPage (0);
        ed = nullptr;
        return ok;
    }
    static juce::AudioProcessorParameter* findParam (juce::AudioProcessor& p, const juce::String& pid)
    {
        for (auto* prm : p.getParameters())
            if (auto* w = dynamic_cast<juce::AudioProcessorParameterWithID*> (prm))
                if (w->paramID == pid) return prm;
        return nullptr;
    }

    juce::StringArray seedIds, pageNames;
    juce::ApplicationProperties props;
    std::unique_ptr<juce::StandaloneFilterWindow> window;
    std::unique_ptr<juce::StandalonePluginHolder> holder;
};
} // namespace randui
