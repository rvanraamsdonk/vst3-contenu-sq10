#include "Standalone.h"
#include "Theme.h"
#include "Deck.h"

#if JucePlugin_Build_Standalone
 #include <juce_audio_utils/juce_audio_utils.h>
 juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

namespace contenu::standalone
{
#if JucePlugin_Build_Standalone
namespace
{
    juce::StandalonePluginHolder* holder()
    {
        return juce::JUCEApplicationBase::isStandaloneApp() ? juce::StandalonePluginHolder::getInstance() : nullptr;
    }

    juce::Font labelFont()  { return juce::FontOptions (brand::sans()).withHeight (12.5f); }
    juce::Font groupFont()  { return juce::FontOptions (brand::sansBold()).withHeight (10.0f).withKerningFactor (0.18f); }

    /** One MIDI input: an LED and the device's name. A click switches it on or off. */
    class MidiRow final : public juce::Component
    {
    public:
        MidiRow (juce::AudioDeviceManager& m, juce::MidiDeviceInfo d) : manager (m), device (std::move (d))
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            setRepaintsOnMouseActivity (true);
        }

        void paint (juce::Graphics& g) override
        {
            const auto on = manager.isMidiInputDeviceEnabled (device.identifier);
            auto r = getLocalBounds();

            if (isMouseOver())
            {
                g.setColour (colours::highlight);
                g.fillRoundedRectangle (r.toFloat().reduced (0.0f, 1.0f), 5.0f);
            }

            deck::drawLed (g, r.removeFromLeft (26).toFloat().getCentre(), 6.0f, on);
            g.setColour (on ? colours::text : colours::muted);
            g.setFont (labelFont());
            g.drawText (device.name, r.withTrimmedRight (8), juce::Justification::centredLeft, true);
        }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! e.mouseWasDraggedSinceMouseDown() && getLocalBounds().contains (e.getPosition()))
            {
                manager.setMidiInputDeviceEnabled (device.identifier, ! manager.isMidiInputDeviceEnabled (device.identifier));
                repaint();
            }
        }

    private:
        juce::AudioDeviceManager& manager;
        juce::MidiDeviceInfo device;
    };

    /** The kit's look, with the drop-down lists in the panel's own text size. */
    class PanelLook final : public brand::LookAndFeel
    {
    public:
        juce::Font getComboBoxFont (juce::ComboBox&) override { return labelFont(); }
    };

    class SettingsPanel final : public juce::Component, private juce::ChangeListener, private juce::Timer
    {
    public:
        explicit SettingsPanel (brand::Product p)
            : product (std::move (p)), manager (holder()->deviceManager),
              sendsMidi (holder()->processor != nullptr && holder()->processor->producesMidi())
        {
            setLookAndFeel (&look);

            for (auto* box : { &driver, &output, &rate, &buffer, &midiOut })
            {
                box->setColour (juce::ComboBox::backgroundColourId, colours::panel);
                box->setColour (juce::ComboBox::outlineColourId, colours::rule);
                box->setColour (juce::ComboBox::textColourId, colours::text);
                box->setColour (juce::ComboBox::arrowColourId, colours::muted);
                box->setColour (juce::ComboBox::focusedOutlineColourId, colours::rule);
                box->setTextWhenNothingSelected ("None");
                box->setTextWhenNoChoicesAvailable ("None found");
                addChildComponent (*box);
            }

            driver.onChange = [this] { manager.setCurrentAudioDeviceType (driver.getText(), true); showError ({}); };
            output.onChange = [this]
            {
                auto setup = manager.getAudioDeviceSetup();
                setup.outputDeviceName = output.getText();
                setup.useDefaultOutputChannels = true;
                apply (setup);
            };
            rate.onChange = [this]
            {
                auto setup = manager.getAudioDeviceSetup();
                if (juce::isPositiveAndBelow (rate.getSelectedItemIndex(), rates.size()))
                    setup.sampleRate = rates[rate.getSelectedItemIndex()];
                apply (setup);
            };
            buffer.onChange = [this]
            {
                auto setup = manager.getAudioDeviceSetup();
                if (juce::isPositiveAndBelow (buffer.getSelectedItemIndex(), buffers.size()))
                    setup.bufferSize = buffers[buffer.getSelectedItemIndex()];
                apply (setup);
            };
            midiOut.onChange = [this]
            {
                const auto index = midiOut.getSelectedItemIndex() - 1; // the first item is "None"
                manager.setDefaultMidiOutputDevice (juce::isPositiveAndBelow (index, midiOutputs.size()) ? midiOutputs[index].identifier : juce::String());
                if (auto* h = holder())
                    h->player.setMidiOutput (manager.getDefaultMidiOutput());
            };

            test.onClick = [this] { manager.playTestSound(); };
            test.setTooltip ("Plays a short tone on the chosen output");
            addAndMakeVisible (test);

            if (auto* type = manager.getCurrentDeviceTypeObject())
                type->scanForDevices();

            manager.addChangeListener (this);
            refresh();
            startTimer (1000);
        }

        ~SettingsPanel() override
        {
            manager.removeChangeListener (this);

            if (auto* h = holder())
                h->saveAudioDeviceState(); // kept at once, not only when the app closes

            setLookAndFeel (nullptr);
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (colours::background);
            brand::drawBadge (g, badgeArea, product, colours::text);

            for (const auto& group : groups)
            {
                g.setColour (colours::muted);
                g.setFont (groupFont());
                g.drawText (group.name, group.area, juce::Justification::centredLeft, false);
                const auto rule = group.area.withTrimmedLeft (juce::GlyphArrangement::getStringWidthInt (groupFont(), group.name) + 8);
                g.setColour (colours::rule);
                g.fillRect (rule.withHeight (1).withY (rule.getCentreY()));
            }

            g.setFont (labelFont());
            g.setColour (colours::muted);
            for (const auto& label : labels)
                g.drawText (label.name, label.area, juce::Justification::centredLeft, false);

            g.setColour (error.isNotEmpty() ? colours::error : colours::muted);
            g.setFont (error.isNotEmpty() ? labelFont() : deck::mono (11.5f));
            g.drawFittedText (error.isNotEmpty() ? error : status, statusArea, juce::Justification::centredLeft, 2);

            if (midiRows.isEmpty())
            {
                g.setColour (colours::faint);
                g.setFont (labelFont());
                g.drawText ("No MIDI inputs found", noMidiArea, juce::Justification::centredLeft, false);
            }

            brand::drawMaker (g, makerArea, colours::faint);
        }

    private:
        static constexpr int width = 460, margin = 24, rowHeight = 28, rowGap = 8, labelWidth = 104;

        struct Group { juce::String name; juce::Rectangle<int> area; };
        struct Label { juce::String name; juce::Rectangle<int> area; };

        void apply (const juce::AudioDeviceManager::AudioDeviceSetup& setup)
        {
            showError (manager.setAudioDeviceSetup (setup, true));
        }

        void showError (const juce::String& message)
        {
            error = message.trim();
            refresh();
        }

        void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }

        void timerCallback() override // devices that are plugged in or pulled out while the panel is open
        {
            if (juce::MidiInput::getAvailableDevices() != midiInputs || (sendsMidi && juce::MidiOutput::getAvailableDevices() != midiOutputs))
                refresh();
        }

        /** Pulls everything from the device manager and lays the panel out again. */
        void refresh()
        {
            const auto none = juce::dontSendNotification;
            auto* device = manager.getCurrentAudioDevice();

            driver.clear (none);
            for (auto* type : manager.getAvailableDeviceTypes())
                driver.addItem (type->getTypeName(), driver.getNumItems() + 1);
            driver.setText (manager.getCurrentAudioDeviceType(), none);
            driver.setVisible (driver.getNumItems() > 1);

            output.clear (none);
            if (auto* type = manager.getCurrentDeviceTypeObject())
                output.addItemList (type->getDeviceNames (false), 1);
            output.setText (device != nullptr ? device->getName() : juce::String(), none);
            if (device == nullptr)
                output.setSelectedId (0, none);
            output.setVisible (true);

            rates.clear();
            buffers.clear();
            rate.clear (none);
            buffer.clear (none);

            if (device != nullptr)
            {
                const auto currentRate = device->getCurrentSampleRate();
                rates = device->getAvailableSampleRates();
                buffers = device->getAvailableBufferSizes();

                for (int i = 0; i < rates.size(); ++i)
                {
                    rate.addItem (juce::String (juce::roundToInt (rates[i])) + " Hz", i + 1);
                    if (std::abs (rates[i] - currentRate) < 1.0)
                        rate.setSelectedItemIndex (i, none);
                }

                for (int i = 0; i < buffers.size(); ++i)
                {
                    buffer.addItem (juce::String (buffers[i]) + " samples  (" + juce::String (buffers[i] * 1000.0 / juce::jmax (1.0, currentRate), 1) + " ms)", i + 1);
                    if (buffers[i] == device->getCurrentBufferSizeSamples())
                        buffer.setSelectedItemIndex (i, none);
                }

                const auto latency = device->getOutputLatencyInSamples() + device->getCurrentBufferSizeSamples();
                status = juce::String (device->getActiveOutputChannels().countNumberOfSetBits()) + " OUT   "
                       + juce::String (device->getCurrentBitDepth()) + " BIT   "
                       + juce::String (latency * 1000.0 / juce::jmax (1.0, currentRate), 1) + " MS";
            }
            else
            {
                status = "NO OUTPUT";
            }

            rate.setVisible (true);
            buffer.setVisible (true);
            rate.setEnabled (rates.size() > 1);
            buffer.setEnabled (buffers.size() > 1);
            test.setEnabled (device != nullptr);

            midiInputs = juce::MidiInput::getAvailableDevices();
            midiRows.clear();
            for (const auto& input : midiInputs)
                addAndMakeVisible (midiRows.add (new MidiRow (manager, input)));

            midiOut.clear (none);
            midiOut.setVisible (sendsMidi);
            if (sendsMidi)
            {
                midiOutputs = juce::MidiOutput::getAvailableDevices();
                midiOut.addItem ("None", 1);
                midiOut.setSelectedId (1, none);
                for (int i = 0; i < midiOutputs.size(); ++i)
                {
                    midiOut.addItem (midiOutputs[i].name, i + 2);
                    if (midiOutputs[i].identifier == manager.getDefaultMidiOutputIdentifier())
                        midiOut.setSelectedId (i + 2, none);
                }
            }

            layout();
            repaint();
        }

        void layout()
        {
            groups.clear();
            labels.clear();
            auto area = juce::Rectangle<int> (width, 4000).reduced (margin, 0);
            area.removeFromTop (20);
            badgeArea = area.removeFromTop (20);
            area.removeFromTop (16);

            const auto group = [&] (const juce::String& name)
            {
                groups.push_back ({ name, area.removeFromTop (16) });
                area.removeFromTop (10);
            };
            const auto row = [&] (const juce::String& name, juce::ComboBox& box)
            {
                if (! box.isVisible())
                    return;
                auto r = area.removeFromTop (rowHeight);
                labels.push_back ({ name, r.removeFromLeft (labelWidth) });
                box.setBounds (r);
                area.removeFromTop (rowGap);
            };

            group ("AUDIO");
            row ("Driver", driver);
            row ("Output", output);
            row ("Sample rate", rate);
            row ("Buffer", buffer);

            auto foot = area.removeFromTop (rowHeight + 2);
            test.setBounds (foot.removeFromRight (76));
            statusArea = foot.withTrimmedLeft (labelWidth).withTrimmedRight (10);
            area.removeFromTop (18);

            group ("MIDI INPUTS");
            if (midiRows.isEmpty())
                noMidiArea = area.removeFromTop (rowHeight);
            for (auto* r : midiRows)
                r->setBounds (area.removeFromTop (rowHeight));

            if (sendsMidi)
            {
                area.removeFromTop (18);
                group ("MIDI OUTPUT");
                row ("Send to", midiOut);
            }

            area.removeFromTop (16);
            makerArea = area.removeFromTop (18);
            setSize (width, makerArea.getBottom() + 18);
        }

        brand::Product product;
        juce::AudioDeviceManager& manager;
        const bool sendsMidi;
        PanelLook look;
        juce::ComboBox driver, output, rate, buffer, midiOut;
        juce::TextButton test { "Test" };
        juce::OwnedArray<MidiRow> midiRows;
        juce::Array<juce::MidiDeviceInfo> midiInputs, midiOutputs;
        juce::Array<double> rates;
        juce::Array<int> buffers;
        juce::String status, error;
        std::vector<Group> groups;
        std::vector<Label> labels;
        juce::Rectangle<int> badgeArea, statusArea, noMidiArea, makerArea;
        juce::TooltipWindow tooltips { this, 600 };
    };
}

bool isStandalone() { return holder() != nullptr; }

std::unique_ptr<juce::Component> createSettingsPanel (const brand::Product& product)
{
    if (holder() == nullptr)
        return {};

    return std::make_unique<SettingsPanel> (product);
}

/** The title bar: the product badge on the panel colour, with a hairline under it. */
class Window::Chrome final : public juce::LookAndFeel_V4
{
public:
    explicit Chrome (brand::Product p) : product (std::move (p)) {}

    void drawDocumentWindowTitleBar (juce::DocumentWindow&, juce::Graphics& g, int w, int h, int, int, const juce::Image*, bool) override
    {
        g.fillAll (colours::background);
        g.setColour (colours::rule);
        g.fillRect (0, h - 1, w, 1);
        brand::drawBadge (g, juce::Rectangle<int> (12, 0, w - 24, h - 1), product, colours::muted, 11.0f);
    }

private:
    brand::Product product;
    juce::SharedResourcePointer<brand::LookAndFeel> typefaces; // keeps the brand typefaces loaded
};

Window::Window (juce::Component& e, const brand::Product& product) : editor (e)
{
    if (holder() == nullptr)
        return;

    chrome = std::make_unique<Chrome> (product);
    editor.addComponentListener (this);
    attach();
}

Window::~Window()
{
    editor.removeComponentListener (this);

    if (window != nullptr)
        window->setLookAndFeel (nullptr);
}

void Window::componentParentHierarchyChanged (juce::Component&)
{
    // not in the middle of the window taking its content: once it is settled
    juce::MessageManager::callAsync ([safe = juce::WeakReference<Window> (this)] { if (safe != nullptr) safe->attach(); });
}

void Window::attach()
{
    auto* top = dynamic_cast<juce::DocumentWindow*> (editor.getTopLevelComponent());

    if (top == nullptr || top == window.getComponent() || holder() == nullptr)
        return;

    window = top;
    top->setBackgroundColour (colours::background);
    top->setLookAndFeel (chrome.get());

    for (auto* child : top->getChildren())
        if (auto* button = dynamic_cast<juce::TextButton*> (child))
            if (button->getButtonText() == "Options")
                button->setVisible (false);

    // First run (nothing saved yet): every MIDI input on.
    auto* h = holder();
    if (h->settings != nullptr && ! h->settings->containsKey ("audioSetup"))
    {
        for (const auto& input : juce::MidiInput::getAvailableDevices())
            h->deviceManager.setMidiInputDeviceEnabled (input.identifier, true);

        h->saveAudioDeviceState();
    }
}

#else // not built as a standalone app

bool isStandalone() { return false; }
std::unique_ptr<juce::Component> createSettingsPanel (const brand::Product&) { return {}; }
class Window::Chrome {};
Window::Window (juce::Component& e, const brand::Product&) : editor (e) {}
Window::~Window() = default;
void Window::componentParentHierarchyChanged (juce::Component&) {}
void Window::attach() {}

#endif

void showSettings (const brand::Product& product, juce::Component* parent)
{
    auto panel = createSettingsPanel (product);

    if (panel == nullptr)
        return;

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (panel.release());
    options.dialogTitle = product.name + " audio and MIDI";
    options.dialogBackgroundColour = colours::background;
    options.componentToCentreAround = parent;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.launchAsync();
}

void addMenuItems (juce::PopupMenu& menu, const brand::Product& product, juce::Component* parent)
{
    if (! isStandalone())
        return;

    menu.addItem ("Audio and MIDI settings...", [product, safe = juce::Component::SafePointer<juce::Component> (parent)]
    {
        showSettings (product, safe.getComponent());
    });
    menu.addSeparator();
}
}
