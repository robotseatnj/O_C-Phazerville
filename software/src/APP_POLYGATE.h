// PolyGate: round-robin gate distributor.
// TR1 = trigger in, TR2 = reset, A-D = gates out.
// Left encoder = voices (2-4), right encoder = gate length.
#ifdef ENABLE_APP_POLYGATE

// --- core (no hardware access) ---
class PolyGateCore {
public:
  static constexpr uint32_t kTickHz = 16666;
  // minimum low time before a gate rises again, so the next module sees an edge
  static constexpr uint32_t kRetriggerGapMs = 2;
  static constexpr uint32_t kGapTicks = kRetriggerGapMs * kTickHz / 1000;
  static constexpr int kMinMs = 10, kMaxMs = 30000, kDefaultMs = 2000;

  int voices = 4;
  int length_ms = kDefaultMs;

  void Reset() {
    for (int i = 0; i < 4; ++i) {
      remaining_[i] = gap_[i] = 0;
      high_[i] = false;
      low_[i] = kGapTicks;
    }
    next_ = 0;
  }

  void Trigger() {
    if (next_ >= voices) next_ = 0;
    gap_[next_] = kGapTicks - low_[next_];
    remaining_[next_] = static_cast<uint32_t>(length_ms) * kTickHz / 1000;
    ++next_;
  }

  void Tick() {
    for (int i = 0; i < 4; ++i) {
      high_[i] = false;
      if (gap_[i]) {
        --gap_[i];
      } else if (remaining_[i]) {
        --remaining_[i];
        high_[i] = true;
      }
      if (high_[i]) low_[i] = 0;
      else if (low_[i] < kGapTicks) ++low_[i];
    }
  }

  void ChangeVoices(int dir) { voices = constrain(voices + dir, 2, 4); }

  void ChangeLength(int dir) {
    for (; dir > 0; --dir) length_ms += Step(length_ms);
    for (; dir < 0; ++dir) length_ms -= Step(length_ms - 1);
    length_ms = constrain(length_ms, kMinMs, kMaxMs);
  }

  bool high(int i) const { return high_[i]; }
  int next() const { return next_ < voices ? next_ : 0; }

private:
  static int Step(int ms) {
    return ms < 100 ? 10 : ms < 1000 ? 50 : ms < 5000 ? 250 : ms < 10000 ? 500 : 1000;
  }
  uint32_t remaining_[4], gap_[4], low_[4];
  bool high_[4];
  int next_;
};
// --- end core ---

static PolyGateCore polygate;

static void POLYGATE_outputs() {
  for (int i = 0; i < 4; ++i)
    OC::DAC::set_octave(static_cast<DAC_CHANNEL>(i), polygate.high(i) ? 5 : 0);
}

void POLYGATE_init() {
  polygate.voices = 4;
  polygate.length_ms = PolyGateCore::kDefaultMs;
  polygate.Reset();
}

static constexpr size_t POLYGATE_storageSize() { return 4; }

static size_t POLYGATE_save(void *storage) {
  uint8_t *p = static_cast<uint8_t *>(storage);
  p[0] = polygate.length_ms & 0xff;
  p[1] = polygate.length_ms >> 8;
  p[2] = polygate.voices;
  p[3] = 0;
  return POLYGATE_storageSize();
}

static size_t POLYGATE_restore(const void *storage) {
  const uint8_t *p = static_cast<const uint8_t *>(storage);
  polygate.length_ms = constrain(p[0] | (p[1] << 8), PolyGateCore::kMinMs, PolyGateCore::kMaxMs);
  polygate.voices = constrain(static_cast<int>(p[2]), 2, 4);
  return POLYGATE_storageSize();
}

void POLYGATE_isr() {
  // reset first, so a simultaneous trigger lands on A
  if (OC::DigitalInputs::clocked<OC::DIGITAL_INPUT_2>()) polygate.Reset();
  if (OC::DigitalInputs::clocked<OC::DIGITAL_INPUT_1>()) polygate.Trigger();
  polygate.Tick();
  POLYGATE_outputs();
}

void POLYGATE_handleAppEvent(OC::AppEvent event) {
  if (event == OC::APP_EVENT_SUSPEND) {
    polygate.Reset();
    POLYGATE_outputs();
  }
}

void POLYGATE_loop() {}

void POLYGATE_menu() {
  graphics.setPrintPos(1, 2);
  graphics.print("PolyGate");
  graphics.drawHLine(0, 12, 128);
  graphics.setPrintPos(1, 16);
  graphics.printf("Voices %d", polygate.voices);
  graphics.setPrintPos(1, 27);
  graphics.printf("Length %d.%02ds", polygate.length_ms / 1000, (polygate.length_ms % 1000) / 10);

  for (int i = 0; i < 4; ++i) {
    const int x = 6 + i * 32;
    if (polygate.high(i)) graphics.drawRect(x, 40, 20, 12);
    else graphics.drawFrame(x, 40, 20, 12);
    graphics.setPrintPos(x + 7, 55);
    graphics.print(i < polygate.voices ? static_cast<char>('A' + i) : '-');
    if (i == polygate.next()) graphics.drawHLine(x, 63, 20);
  }
}

void POLYGATE_screensaver() { POLYGATE_menu(); }

void POLYGATE_handleButtonEvent(const UI::Event &) {}

void POLYGATE_handleEncoderEvent(const UI::Event &event) {
  if (event.control == OC::CONTROL_ENCODER_L) polygate.ChangeVoices(event.value);
  if (event.control == OC::CONTROL_ENCODER_R) polygate.ChangeLength(event.value);
}

#endif  // ENABLE_APP_POLYGATE
