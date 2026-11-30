// Capture de l'interface (vérification sous Linux, sans hôte) :
//   makam_ui_snapshot sortie.png
// Charge le processeur, lui fait jouer un Mi3 de synthèse (pour que l'affichage de note et du temps de
// décision soit rempli), ouvre l'éditeur et l'enregistre en PNG.
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include <cmath>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<juce::AudioProcessor> p (createPluginFilter());
    auto* proc = dynamic_cast<MakamShifterProcessor*> (p.get());
    proc->setPlayConfigDetails (2, 2, 48000.0, 256);
    proc->prepareToPlay (48000.0, 256);
    proc->applyPreset (1, 2);   // Bayati sur Ré (comme le bouton Appliquer)
    for (int k = 0; k < 40; ++k) juce::MessageManager::getInstance()->runDispatchLoopUntil (5);

    juce::AudioBuffer<float> buf (2, 256);
    juce::MidiBuffer midi;
    const double f = 164.81;
    double ph = 0.0;
    for (int b = 0; b < 200; ++b)
    {
        for (int i = 0; i < 256; ++i)
        {
            const double t = (b * 256 + i) / 48000.0 - 0.1;
            float v = 0.f;
            if (t >= 0.0)
            {
                for (int h = 1; h <= 8; ++h) v += (float) (std::sin (2.0 * juce::MathConstants<double>::pi * f * h * t + ph) / h);
                v *= (float) (0.3 * std::exp (-t * 2.0));
                if (t < 0.001) v += (float) (0.2 * (std::rand() / (double) RAND_MAX - 0.5));   // médiator
            }
            buf.setSample (0, i, v); buf.setSample (1, i, v);
        }
        proc->processBlock (buf, midi);
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
    ed->setVisible (true);
    for (int k = 0; k < 20; ++k) juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "ui.png"));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("capture : %s (%dx%d), latence annoncée %d\n", out.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight(), proc->getLatencySamples());
    ed.reset();
    p.reset();
    return 0;
}
