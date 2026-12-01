// Presets : usine (fichiers XML de presets/<plugin>/ intégrés au plugin à la compilation) et utilisateur
// (fichiers XML dans Documents/RandM4L/<plugin>/Presets). Un preset est l'état des paramètres au même format
// que la sauvegarde du plugin : <RandSynth presetName=".." category=".."><PARAM id=".." value=".."/>...</RandSynth>.
// Un paramètre absent du fichier prend sa valeur par défaut (les presets d'usine peuvent donc être partiels).
// Pour créer un preset d'usine : l'enregistrer depuis le plugin, copier le fichier dans presets/<plugin>/, recompiler.
#pragma once

#include <atomic>
#include <functional>

#include <juce_audio_processors/juce_audio_processors.h>

namespace rpreset
{
struct FactoryPreset
{
    juce::String name, category, xml;
};

// Lecture des presets intégrés (BinaryData de juce_add_binary_data) : tri par nom de fichier d'origine,
// nom affiché = attribut presetName, sinon nom du fichier sans « 01 » ni extension.
template <typename GetResource>
std::vector<FactoryPreset> readFactory (int count, const char* const* names, const char* const* originalFiles, GetResource get)
{
    std::vector<std::pair<juce::String, FactoryPreset>> v;
    for (int i = 0; i < count; ++i)
    {
        int size = 0;
        const char* data = get (names[i], size);
        if (data == nullptr || size <= 0)
            continue;
        FactoryPreset f;
        f.xml = juce::String::fromUTF8 (data, size);
        const juce::String file = originalFiles[i];
        if (auto x = juce::parseXML (f.xml))
        {
            f.name = x->getStringAttribute ("presetName");
            f.category = x->getStringAttribute ("category", "Usine");
        }
        if (f.name.isEmpty())
            f.name = file.upToLastOccurrenceOf (".", false, false).trimCharactersAtStart ("0123456789 _-");
        v.push_back ({ file, f });
    }
    std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.first.compareNatural (b.first) < 0; });
    std::vector<FactoryPreset> out;
    for (auto& e : v)
        out.push_back (e.second);
    return out;
}

class PresetManager
{
public:
    struct Entry
    {
        juce::String name, category;
        bool user = false;
        int factoryIndex = -1;
        juce::File file;
    };

    // folder : dossier partagé (RandSynth et RandSynth FX utilisent le même, leurs presets sont compatibles)
    PresetManager (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& s, juce::String folder,
                   std::vector<FactoryPreset> factoryPresets, juce::StringArray excludedIds = {})
        : proc (p), apvts (s), folderName (std::move (folder)), factory (std::move (factoryPresets)), excluded (std::move (excludedIds))
    {
        markClean();
    }

    static constexpr const char* kExt = ".xml";

    juce::File baseDir() const
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("RandM4L").getChildFile (folderName);
    }
    juce::File userDir() const { return baseDir().getChildFile ("Presets"); }

    // usine (ordre des fichiers), puis utilisateur (ordre alphabétique)
    std::vector<Entry> list() const
    {
        std::vector<Entry> out;
        for (int i = 0; i < (int) factory.size(); ++i)
            out.push_back ({ factory[(size_t) i].name, factory[(size_t) i].category, false, i, {} });
        auto files = userDir().findChildFiles (juce::File::findFiles, false, juce::String ("*") + kExt);
        std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
                   { return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0; });
        for (auto& f : files)
            out.push_back ({ f.getFileNameWithoutExtension(), "Mes presets", true, -1, f });
        return out;
    }

    juce::String currentName() const { return apvts.state.getProperty ("presetName").toString(); }
    bool currentIsUser() const { return (bool) apvts.state.getProperty ("presetUser", false); }

    int indexOfCurrent (const std::vector<Entry>& l) const
    {
        const auto n = currentName();
        const bool u = currentIsUser();
        for (int i = 0; i < (int) l.size(); ++i)
            if (l[(size_t) i].name == n && l[(size_t) i].user == u)
                return i;
        return -1;
    }

    std::unique_ptr<juce::XmlElement> xmlFor (const Entry& e) const
    {
        if (e.user)
            return juce::parseXML (e.file);
        if (e.factoryIndex >= 0 && e.factoryIndex < (int) factory.size())
            return juce::parseXML (factory[(size_t) e.factoryIndex].xml);
        return {};
    }

    bool load (const Entry& e)
    {
        auto x = xmlFor (e);
        if (x == nullptr)
            return false;
        apply (*x);
        setCurrent (e.name, e.user);
        return true;
    }

    void resetToDefaults()
    {
        juce::XmlElement empty ("empty");
        apply (empty);
        setCurrent ({}, false);
    }

    static juce::String sanitize (const juce::String& n)
    {
        return juce::File::createLegalFileName (n.trim()).trim();
    }

    juce::File fileFor (const juce::String& name) const { return userDir().getChildFile (sanitize (name) + kExt); }

    // écrit tous les paramètres (fichier complet, réutilisable tel quel comme preset d'usine)
    juce::Result save (const juce::String& rawName)
    {
        const auto name = sanitize (rawName);
        if (name.isEmpty())
            return juce::Result::fail ("Nom vide");
        if (! userDir().createDirectory())
            return juce::Result::fail ("Impossible de créer " + userDir().getFullPathName());
        juce::XmlElement x (apvts.state.getType().toString());
        x.setAttribute ("presetName", name);
        x.setAttribute ("category", "Perso");
        x.setAttribute ("plugin", proc.getName());
        for (auto* p : proc.getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            {
                if (excluded.contains (rp->paramID))
                    continue;
                auto* c = x.createNewChildElement ("PARAM");
                c->setAttribute ("id", rp->paramID);
                c->setAttribute ("value", (double) rp->convertFrom0to1 (rp->getValue()));
            }
        if (saveExtra) saveExtra (x);   // données hors paramètres (ex. motifs perso de RandFlamenco)
        if (! x.writeTo (fileFor (name)))
            return juce::Result::fail ("Écriture impossible : " + fileFor (name).getFullPathName());
        setCurrent (name, true);
        return juce::Result::ok();
    }

    bool remove (const Entry& e)
    {
        if (! e.user || ! e.file.deleteFile())
            return false;
        if (currentIsUser() && currentName() == e.name)
            setCurrent ({}, false);
        if (startupSpec() == spec (e))
            setStartup (nullptr);
        return true;
    }

    // ---- preset chargé à l'ouverture d'une nouvelle instance (pas quand l'hôte restaure une session)
    static juce::String spec (const Entry& e) { return (e.user ? "user:" : "factory:") + e.name; }
    juce::File startupFile() const { return baseDir().getChildFile ("startup.txt"); }
    juce::String startupSpec() const { return startupFile().existsAsFile() ? startupFile().loadFileAsString().trim() : juce::String(); }
    void setStartup (const Entry* e)
    {
        if (e == nullptr)
            startupFile().deleteFile();
        else if (baseDir().createDirectory())
            startupFile().replaceWithText (spec (*e));
    }
    void loadStartup()
    {
        // désactivable (tests automatiques : rendu identique quels que soient les réglages de la machine)
        if (juce::SystemStats::getEnvironmentVariable ("RANDM4L_NO_STARTUP_PRESET", {}).isNotEmpty())
            return;
        const auto s = startupSpec();
        if (s.isEmpty())
            return;
        for (auto& e : list())
            if (spec (e) == s)
            {
                load (e);
                return;
            }
    }

    // ---- « modifié » : comparaison avec les valeurs au dernier chargement / enregistrement
    // données hors paramètres enregistrées avec les presets (facultatif) : écriture dans l'élément du preset,
    // relecture au chargement (élément sans ces données = valeurs d'origine)
    std::function<void (juce::XmlElement&)> saveExtra;
    std::function<void (const juce::XmlElement&)> loadExtra;
    std::atomic<bool> extraDirty { false };   // une donnée hors paramètres a changé depuis le dernier chargement

    void markClean()
    {
        extraDirty.store (false);
        const juce::SpinLock::ScopedLockType sl (lock);
        snapshot.clear();
        for (auto* p : proc.getParameters())
            snapshot.push_back (p->getValue());
    }
    bool isDirty() const
    {
        if (extraDirty.load()) return true;
        const juce::SpinLock::ScopedLockType sl (lock);
        const auto& ps = proc.getParameters();
        if (snapshot.size() != (size_t) ps.size())
            return false;
        for (int i = 0; i < ps.size(); ++i)
        {
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (ps[i]))
                if (excluded.contains (rp->paramID))
                    continue;
            if (std::abs (ps[i]->getValue() - snapshot[(size_t) i]) > 1.0e-4f)
                return true;
        }
        return false;
    }

private:
    void apply (const juce::XmlElement& x)
    {
        for (auto* p : proc.getParameters())
        {
            auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p);
            if (rp == nullptr || excluded.contains (rp->paramID))
                continue;
            float norm = rp->getDefaultValue();
            if (auto* c = x.getChildByAttribute ("id", rp->paramID))
                norm = rp->convertTo0to1 ((float) c->getDoubleAttribute ("value", rp->convertFrom0to1 (norm)));
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (norm);
            rp->endChangeGesture();
        }
        if (loadExtra) loadExtra (x);
    }
    void setCurrent (const juce::String& name, bool user)
    {
        apvts.state.setProperty ("presetName", name, nullptr);
        apvts.state.setProperty ("presetUser", user, nullptr);
        markClean();
    }

    juce::AudioProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    juce::String folderName;
    std::vector<FactoryPreset> factory;
    juce::StringArray excluded;
    std::vector<float> snapshot;
    juce::SpinLock lock;
};
} // namespace rpreset
