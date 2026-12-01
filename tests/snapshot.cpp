// Génère des captures PNG de l'interface (Found, milieu, Bad Mood)
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_gui_basics/juce_gui_basics.h>
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    GlueProcessor proc;
    for (float mood : { 0.0f, 50.0f, 100.0f })
    {
        proc.apvts.getParameter ("mood")->setValueNotifyingHost (mood / 100.0f);
        proc.apvts.getParameter ("glue")->setValueNotifyingHost (0.62f);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::File out (juce::String (argc > 1 ? argv[1] : ".") + "/ui_mood" + juce::String ((int) mood) + ".png");
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
    }
    return 0;
}
