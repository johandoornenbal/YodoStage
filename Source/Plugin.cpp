#include "Display.h"
#include "Reaper.h"

namespace stage {
class Processor final : public AudioProcessor {
public:
    Reaper reaper;
    Processor():AudioProcessor(BusesProperties().withInput("In",AudioChannelSet::stereo(),true)
                                              .withOutput("Out",AudioChannelSet::stereo(),true)) {}
    VST3ClientExtensions* getVST3ClientExtensions() override { return &reaper; }
    bool isBusesLayoutSupported(const BusesLayout& b) const override {
        return !b.getMainInputChannelSet().isDisabled() && b.getMainInputChannelSet()==b.getMainOutputChannelSet();
    }
    const String getName() const override { return "YodoStage"; }
    void prepareToPlay(double rate,int) override { reaper.tap.prepare(rate); }
    void releaseResources() override {}
    bool supportsDoublePrecisionProcessing() const override { return true; }
    void processBlock(AudioBuffer<float>& b,MidiBuffer&) override { reaper.tap.push(b); }
    void processBlock(AudioBuffer<double>& b,MidiBuffer&) override { reaper.tap.push(b); }
    double getTailLengthSeconds() const override { return 0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int,const String&) override {}
    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;
    void getStateInformation(MemoryBlock&) override {}
    void setStateInformation(const void*,int) override {}
};

class Editor final : public AudioProcessorEditor, private Timer, private KeyListener {
    Processor& owner;
    Display display;
    Spectra spectra;
    double paused=0,freezeStart=0;
    void timerCallback() override {
        double now=Time::getMillisecondCounterHiRes()*.001;
        if(display.freeze.getToggleState()) {
            if(!freezeStart) freezeStart=now;
            return;
        }
        if(freezeStart) { paused+=now-freezeStart; freezeStart=0; }
        std::vector<Track> frame;
        display.status=owner.reaper.read(frame,now-paused);
        if(display.spectrum.getToggleState()) spectra.capture(owner.reaper.host,frame,display.expand.getToggleState());
        else spectra.media.clear();
        display.destination=owner.reaper.destination;
        display.scene.update(std::move(frame));
        display.repaint();
    }
    void toggleScreen() {
        if(display.isOnDesktop()) {
            display.setAlwaysOnTop(false);
            display.removeFromDesktop();
            addAndMakeVisible(display);
            display.screen.setButtonText("Full screen");
            resized();
        } else {
            auto monitor=Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds());
            if(!monitor) return;
            auto area=monitor->totalArea;
            removeChildComponent(&display);
            display.setBounds(area);
            display.addToDesktop(ComponentPeer::windowIsTemporary);
            display.setAlwaysOnTop(true);
            display.setVisible(true);
            display.toFront(true);
            display.screen.setButtonText("Exit full");
        }
        repaint();
    }
public:
    explicit Editor(Processor& p):AudioProcessorEditor(p),owner(p) {
        addAndMakeVisible(display);
        display.screen.onClick=[this]{ toggleScreen(); };
        display.addKeyListener(this);
        setResizable(true,true);
        setResizeLimits(1020,540,4096,2400);
        setSize(1100,700);
        timerCallback();
        startTimerHz(25);
    }
    ~Editor() override {
        stopTimer();
        display.removeKeyListener(this);
        if(display.isOnDesktop()) display.removeFromDesktop();
    }
    void resized() override { if(!display.isOnDesktop()) display.setBounds(getLocalBounds()); }
    void paint(Graphics& g) override {
        g.fillAll(ink);
        g.setColour(cream);
        g.drawText("YodoStage is full screen. Click here to return.",getLocalBounds(),Justification::centred);
    }
    void mouseDown(const MouseEvent&) override { if(display.isOnDesktop()) toggleScreen(); }
    bool keyPressed(const KeyPress& key,Component*) override {
        if(display.isOnDesktop() && key==KeyPress::escapeKey) { toggleScreen(); return true; }
        return false;
    }
};
AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new stage::Processor; }
