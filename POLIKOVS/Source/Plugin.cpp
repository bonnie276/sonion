#include <juce_audio_utils/juce_audio_utils.h>
#include "Synth.h"
using namespace juce;
static String ru(const char* s) { return String::fromUTF8(s); }

// Coordenadas tomadas sobre la foto del panel. tipo: 0 perilla, 1 selector, 2 interruptor
struct Ctl { const char* id; const char* label; int x, y, type; float def; const char* choices; };
static const Ctl ctl[] = { // mismo orden que Params
 {"lfoRate","ЧАСТОТА",404,115,0,.4f,""}, {"lfoWave","РЕЖИМ",508,115,1,0,"Triangulo|Cuadrada|Aleatoria|Ruido"},
 {"tune","НАСТРОЙКА",495,195,0,0,""}, {"glide","ГЛИССАНДО",352,283,0,0,""}, {"volume","ГРОМКОСТЬ",325,378,0,.7f,""},
 {"duo","2-ГОЛ.",477,282,2,0,""},
 {"o1Range","ДИАПАЗОН",620,170,1,1,"16'|8'|4'|2'"}, {"o1Wave","ФОРМА",737,170,1,1,"Triangulo|Sierra|Cuadrada|Pulso 25|Pulso 10"},
 {"o1Mod","МОДУЛЯЦИЯ",601,258,0,0,""}, {"o1Xmod","ГЕНЕРАТОР II",726,258,0,0,""},
 {"o2Range","ДИАПАЗОН",857,170,1,1,"16'|8'|4'|2'"}, {"o2Wave","ФОРМА",974,170,1,2,"Triangulo|Sierra|Cuadrada|Pulso 25|Pulso 10"},
 {"o2Mod","МОДУЛЯЦИЯ",851,258,0,0,""}, {"detune","РАССТРОЙКА",975,255,0,.02f,""},
 {"mix1","ГЕНЕРАТОР I",580,377,0,.8f,""}, {"mix2","ГЕНЕРАТОР II",714,377,0,.6f,""}, {"noise","ШУМ",844,377,0,0,""},
 {"fA","АТАКА",1083,105,0,0,""}, {"fD","ЗАТУХАНИЕ",1083,190,0,.4f,""}, {"fS","ПЬЕДЕСТАЛ",1188,190,0,.3f,""},
 {"fR","ПОСЛЕЗВУЧ.",1288,190,0,.3f,""}, {"fLoop","ПОВТОР",1276,105,2,0,""},
 {"cutoff","ЧАСТОТА СРЕЗА",1090,278,0,.45f,""}, {"reso","РЕЗОНАНС",1192,278,0,.4f,""}, {"bp","ПФ / ФНЧ",1299,282,2,0,""},
 {"fMod","МОДУЛЯЦИЯ",1095,373,0,0,""}, {"fEnv","ОГИБАЮЩАЯ",1205,373,0,.5f,""},
 {"aA","АТАКА",1375,105,0,0,""}, {"aD","ЗАТУХАНИЕ",1470,105,0,.4f,""}, {"aS","ПЬЕДЕСТАЛ",1395,190,0,.8f,""},
 {"aR","ПОСЛЕЗВУЧ.",1487,190,0,.2f,""}, {"aLoop","ПОВТОР",1505,272,2,0,""}, {"aMod","МОДУЛЯЦИЯ",1423,373,0,0,""},
 {"drone","ВКЛ.",1528,368,2,0,""} };
constexpr int N = (int) (sizeof(ctl) / sizeof(Ctl));
static_assert(N * sizeof(float) == sizeof(Params), "tabla y Params no coinciden");

static AudioProcessorValueTreeState::ParameterLayout layout() {
  AudioProcessorValueTreeState::ParameterLayout l;
  for (auto& c : ctl) {
    ParameterID id { c.id, 1 };
    if (c.type == 1) l.add(std::make_unique<AudioParameterChoice>(id, c.id, StringArray::fromTokens(c.choices, "|", ""), (int) c.def));
    else if (c.type == 2) l.add(std::make_unique<AudioParameterBool>(id, c.id, false));
    else l.add(std::make_unique<AudioParameterFloat>(id, c.id, String(c.id) == "tune" || String(c.id) == "detune" ? -1.f : 0.f, 1.f, c.def));
  }
  return l;
}

struct Proc : AudioProcessor {
  AudioProcessorValueTreeState state { *this, nullptr, "POLIKOVS", layout() };
  MidiKeyboardState keys; Synth synth; std::atomic<float>* raw[N];
  Proc() : AudioProcessor(BusesProperties().withOutput("Out", AudioChannelSet::stereo(), true)) {
    for (int i = 0; i < N; ++i) raw[i] = state.getRawParameterValue(ctl[i].id); }
  void prepareToPlay(double sr, int) override { synth.reset((float) sr); keys.reset(); }
  void releaseResources() override {}
  bool isBusesLayoutSupported(const BusesLayout& b) const override {
    return b.getMainOutputChannelSet() == AudioChannelSet::stereo() || b.getMainOutputChannelSet() == AudioChannelSet::mono(); }
  void processBlock(AudioBuffer<float>& buf, MidiBuffer& midi) override {
    ScopedNoDenormals nd;
    keys.processNextMidiBuffer(midi, 0, buf.getNumSamples(), true);
    float v[N]; for (int i = 0; i < N; ++i) v[i] = raw[i]->load();
    Params p; std::memcpy(&p, v, sizeof p);
    auto it = midi.begin();
    for (int s = 0; s < buf.getNumSamples(); ++s) {
      for (; it != midi.end() && (*it).samplePosition <= s; ++it) {
        auto m = (*it).getMessage();
        if (m.isNoteOn()) synth.noteOn(m.getNoteNumber());
        else if (m.isNoteOff()) synth.noteOff(m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { synth.setPedal(false); synth.held.clear(); }
        else if (m.isPitchWheel()) synth.bend = (m.getPitchWheelValue() - 8192) / 8192.f;
        else if (m.isController() && m.getControllerNumber() == 1) synth.wheel = m.getControllerValue() / 127.f;
        else if (m.isController() && m.getControllerNumber() == 64) synth.setPedal(m.getControllerValue() >= 64);
      }
      float out = synth.next(p);
      for (int ch = 0; ch < buf.getNumChannels(); ++ch) buf.setSample(ch, s, out);
    }
  }
  const String getName() const override { return "POLIKOVS"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 8; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const String getProgramName(int) override { return {}; }
  void changeProgramName(int, const String&) override {}
  bool hasEditor() const override { return true; }
  AudioProcessorEditor* createEditor() override;
  void getStateInformation(MemoryBlock& d) override { if (auto x = state.copyState().createXml()) copyXmlToBinary(*x, d); }
  void setStateInformation(const void* d, int n) override {
    if (auto x = getXmlFromBinary(d, n)) if (x->hasTagName("POLIKOVS")) state.replaceState(ValueTree::fromXml(*x)); }
};

struct Look : LookAndFeel_V4 {
  void drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&) override {
    auto r = Rectangle<int>(x, y, w, h).toFloat().reduced(4); auto c = r.getCentre(); float R = r.getWidth() / 2;
    g.setColour(Colours::black); g.fillEllipse(r);
    g.setColour(Colour(0xff2b2d2b)); g.fillEllipse(r.reduced(R * .22f));
    Path p; p.addRectangle(-2.5f, -R * .8f, 5.f, R * .5f);
    g.setColour(Colour(0xffeeeade)); g.fillPath(p, AffineTransform::rotation(a0 + pos * (a1 - a0)).translated(c));
  }
  void drawToggleButton(Graphics& g, ToggleButton& b, bool, bool) override {
    auto r = b.getLocalBounds().toFloat().reduced(3);
    g.setColour(Colours::black); g.fillRect(r);
    g.setColour(Colour(0xffe9e5d6)); g.fillRect(b.getToggleState() ? r.withTrimmedBottom(r.getHeight() * .35f) : r.withTrimmedTop(r.getHeight() * .35f));
  }
};

struct Panel : Component { // dibujo en coordenadas de la foto
  void paint(Graphics& g) override {
    g.addTransform(AffineTransform::translation(-180, -45));
    g.setColour(Colour(0xff151716)); g.fillRect(180, 45, 1560, 600);
    g.setColour(Colour(0xff262a28)); g.fillRect(255, 62, 1335, 385);
    g.setColour(Colour(0xff0b0c0b)); for (int y = 60; y < 630; y += 24) { g.fillRect(186, y, 62, 5); g.fillRect(1672, y, 62, 5); }
    g.setColour(Colour(0xffb9bdb6));
    for (auto r : { Rectangle<int>(343,70,225,97), {262,170,298,273}, {545,125,252,192}, {805,125,230,192},
                    {520,320,515,120}, {1040,66,278,370}, {1322,62,265,372} }) g.drawRect(r, 2);
    g.setFont(FontOptions(58.f, Font::bold)); g.drawText("POLIKOVS", 580, 66, 455, 56, Justification::centred);
    g.setFont(FontOptions(17.f, Font::bold));
    auto t = [&](const char* s, int x, int y) { g.drawText(ru(s), x - 100, y - 10, 200, 20, Justification::centred); };
    t("МОДУЛЯТОР",455,82); t("ГЕНЕРАТОР I",670,137); t("ГЕНЕРАТОР II",920,137); t("МИКШЕР",778,332);
    t("ФИЛЬТР",1180,80); t("УСИЛИТЕЛЬ",1455,77); t("1-ГОЛ.",477,245);
    for (auto& c : ctl) t(c.label, c.x, c.y + (c.type == 2 ? 44 : 49));
  }
};

struct Editor : AudioProcessorEditor {
  Look look; Panel panel; TooltipWindow tips { this };
  OwnedArray<Slider> knobs; OwnedArray<ToggleButton> toggles;
  OwnedArray<AudioProcessorValueTreeState::SliderAttachment> sa; OwnedArray<AudioProcessorValueTreeState::ButtonAttachment> ba;
  MidiKeyboardComponent kb;
  Editor(Proc& p) : AudioProcessorEditor(p), kb(p.keys, MidiKeyboardComponent::horizontalKeyboard) {
    setLookAndFeel(&look); addAndMakeVisible(panel); panel.setBounds(0, 0, 1560, 600);
    for (auto& c : ctl) {
      if (c.type == 2) {
        auto* b = toggles.add(new ToggleButton()); panel.addAndMakeVisible(b); b->setBounds(c.x - 180 - 20, c.y - 45 - 28, 40, 56);
        b->setTooltip(c.id); ba.add(new AudioProcessorValueTreeState::ButtonAttachment(p.state, c.id, *b));
      } else {
        auto* s = knobs.add(new Slider(Slider::RotaryHorizontalVerticalDrag, Slider::NoTextBox));
        int d = c.type == 1 ? 76 : 60; panel.addAndMakeVisible(s); s->setBounds(c.x - 180 - d/2, c.y - 45 - d/2, d, d);
        sa.add(new AudioProcessorValueTreeState::SliderAttachment(p.state, c.id, *s)); s->setPopupDisplayEnabled(true, true, this);
      }
    }
    panel.addAndMakeVisible(kb); kb.setBounds(75, 425, 1410, 165);
    kb.setAvailableRange(41, 88); kb.setKeyWidth(1410.f / 28); kb.setScrollButtonsVisible(false);
    kb.setColour(MidiKeyboardComponent::whiteNoteColourId, Colour(0xffefe6bd));
    panel.setTransform(AffineTransform::scale(0.72f));
    setSize(1123, 432);
  }
  ~Editor() override { setLookAndFeel(nullptr); }
};
AudioProcessorEditor* Proc::createEditor() { return new Editor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Proc(); }
