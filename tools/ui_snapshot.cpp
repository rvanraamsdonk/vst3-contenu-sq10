// Renders the plugin editor to a PNG without a host.
// usage: ui_snapshot <out.png> [scene] [scale] [program number]
// scenes: default (running), stopped, empty (no cables), settings, rear, about, story
#include "../plugin/PluginEditor.h"
#include "contenu/ui/Theme.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String out = argc > 1 ? argv[1] : "ui.png";
    const juce::String scene = argc > 2 ? argv[2] : "default";
    const float scale = argc > 3 ? juce::String (argv[3]).getFloatValue() : 2.0f;
    const int program = argc > 4 ? juce::String (argv[4]).getIntValue() : 2;

    int result = 1;
    {
        Sq10Processor processor;
        processor.editorWidth.store (Sq10Editor::baseWidth);
        processor.setCurrentProgram (program - 1);
        if (scene == "rear") { auto st = processor.getStep (3); st.ratchet = 3; st.chance = 60; processor.setStep (3, st); st = processor.getStep (7); st.slide = true; st.gate = 30; processor.setStep (7, st); }
        if (scene == "empty") processor.setPatch (sq10::Patch());
        processor.setRateAndBufferSizeDetails (48000.0, 512);
        processor.prepareToPlay (48000.0, 512);
        {
            // press START/STOP and let it run, so the lamps and the readings show something
            juce::AudioBuffer<float> buffer (juce::jmax (processor.getTotalNumInputChannels(), processor.getTotalNumOutputChannels()), 512);
            juce::MidiBuffer midi;
            auto* key = processor.apvts.getParameter (ids::startStop);
            if (scene != "stopped") key->setValueNotifyingHost (1.0f);
            for (int i = 0; i < 4; ++i) { buffer.clear(); processor.processBlock (buffer, midi); }
            key->setValueNotifyingHost (0.0f);
            for (int i = 0; i < 150; ++i) { buffer.clear(); processor.processBlock (buffer, midi); }
        }

        contenu::colours::applyTheme (true);
        contenu::brand::LookAndFeel look;
        std::unique_ptr<juce::Component> editor;
        if (scene == "about") { editor = contenu::brand::createAboutPanel (sq10Product(), [] {}, [] {}); editor->setLookAndFeel (&look); }
        else if (scene == "story") editor = createSq10StoryPanel();
        else editor.reset (processor.createEditor());

        if (auto* e = dynamic_cast<Sq10Editor*> (editor.get()))
        {
            if (scene == "settings") e->showSettings (true);
            if (scene == "rear") e->showRear (true);
            for (int i = 0; i < 40; ++i) e->refreshNow();   // lamps, readings, cables
        }
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, scale);
        juce::File file = juce::File::getCurrentWorkingDirectory().getChildFile (out);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat png;
        const bool ok = stream.openedOk() && png.writeImageToStream (image, stream);
        std::printf ("%s %s (%d x %d)\n", ok ? "wrote" : "FAILED", file.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
        editor->setLookAndFeel (nullptr);
        editor.reset();
        result = ok ? 0 : 1;
    }
    return result;
}
