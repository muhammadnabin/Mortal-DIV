#include "sound.h"
#include "SettingsStore.h"
#include "shared.h"

/* Mark 1.26: Bruce Mark 22-proven pattern for this exact board/amp:
 * dedicated tone task + queue created once in setup, LEDC attach-once
 * (10-bit), ledcWriteTone retune + ledcWrite duty after it, never
 * detach, never delay() on a caller, no second LEDC owner.
 * Mark 1.0.0 buzzer retune (2026-12-24): Nabin replaced the mini
 * speaker with a passive magnetic buzzer on the speaker port. The old
 * speaker tuning (duty capped 55-120/1023, most tones 330 Hz-1.6 kHz)
 * was very quiet on the buzzer. A passive magnetic buzzer is loudest
 * near its ~2-2.5 kHz resonance driven by a full 50% square wave, so
 * every tone now sits in the 1.85-2.65 kHz band at near-full duty.
 * Notes stay short with silence gaps and the task always silences
 * after each note, so no continuous load (the Mark 1.25 failure). */

#if defined(BOARD_NM_CYD_C5) && BUZZER_PIN >= 0
#define SOUND_HW 1
#else
#define SOUND_HW 0
#endif

#if SOUND_HW
namespace {

struct Note {
  uint16_t hz;    // 0 = silence gap
  uint16_t ms;
  uint16_t duty;  // 10-bit; 512 = 50% square wave (buzzer loudest)
};

constexpr uint16_t kDutySoft = 384;  // ~37%: still clearly audible tick
constexpr uint16_t kDutyMed  = 448;
constexpr uint16_t kDutyFull = 512;  // 50%: full drive, no attenuation

/* Distinct effect per place: pitch contour, rhythm AND duty differ,
 * so each action is recognisable by ear. All tones remapped into the
 * passive magnetic buzzer resonance band (1.85-2.65 kHz); contours
 * and rhythms preserved from the speaker tuning. */
const Note kBoot[] = {  // hacking intro, total 2400ms = skull animation
  {1865, 120, kDutyMed}, {1975, 120, kDutyMed}, {2093, 120, kDutyFull},
  {2349, 120, kDutyFull}, {0, 120, 0}, {2489, 120, kDutyFull},
  {2349, 120, kDutyMed}, {2489, 120, kDutyFull}, {2637, 120, kDutyFull},
  {0, 120, 0}, {2217, 120, kDutyMed}, {2349, 120, kDutyFull},
  {2489, 120, kDutyFull}, {2349, 120, kDutyMed}, {2093, 120, kDutyMed},
  {2349, 120, kDutyFull}, {2489, 120, kDutyFull}, {2637, 240, kDutyFull},
  {2489, 120, kDutyFull},
};  // 18x120 + 240 = 2400ms
const Note kSelect[]    = {{2093, 30, kDutyFull}, {2489, 55, kDutyFull}};
const Note kBack[]      = {{2489, 30, kDutyFull}, {1975, 55, kDutyMed}};
const Note kMove[]      = {{1865, 25, kDutyMed}};
const Note kKey[]       = {{2637, 20, kDutyMed}};
const Note kScanStart[] = {  // upward sweep
  {1865, 50, kDutyMed}, {2093, 50, kDutyFull},
  {2349, 50, kDutyFull}, {2637, 85, kDutyFull},
};
const Note kScanDone[]  = {  // downward sweep + resolve
  {2637, 45, kDutyFull}, {2349, 45, kDutyFull},
  {2093, 45, kDutyMed}, {2489, 100, kDutyFull},
};
const Note kRadar[]     = {{2349, 45, kDutyFull}, {0, 70, 0}, {2349, 35, kDutyMed}};  // ping + echo
const Note kDetect[]    = {{2637, 45, kDutyFull}, {0, 25, 0}, {2637, 65, kDutyFull}};
const Note kCard[]      = {{2093, 45, kDutyFull}, {2349, 45, kDutyFull}, {2637, 85, kDutyFull}};
const Note kCapture[]   = {{2637, 35, kDutyFull}, {0, 20, 0}, {2093, 60, kDutyFull}};
const Note kJam[]       = {{1865, 70, kDutyFull}, {0, 30, 0}, {1865, 70, kDutyFull}, {0, 30, 0}, {1975, 90, kDutyFull}};
const Note kIrSend[]    = {{2637, 40, kDutyFull}, {2349, 40, kDutyFull}, {1975, 65, kDutyMed}};
const Note kGpsFix[]    = {{1975, 60, kDutyMed}, {2349, 60, kDutyFull}, {2637, 120, kDutyFull}};
const Note kSuccess[]   = {
  {2093, 55, kDutyFull}, {2349, 55, kDutyFull},
  {2489, 55, kDutyFull}, {2637, 120, kDutyFull},
};
const Note kError[]     = {{1975, 110, kDutyFull}, {0, 30, 0}, {1865, 160, kDutyFull}};
const Note kSend[]      = {{2349, 45, kDutyFull}, {2637, 45, kDutyFull}, {2349, 75, kDutyFull}};
const Note kToggleOn[]  = {{2093, 45, kDutyMed}, {2637, 70, kDutyFull}};
const Note kToggleOff[] = {{2637, 40, kDutyMed}, {2349, 40, kDutyMed}, {1975, 85, kDutyMed}};

struct FxDef { const Note* notes; uint8_t count; };
const FxDef kFx[] = {  // order MUST match SoundFx enum
  {kBoot,      sizeof(kBoot) / sizeof(Note)},
  {kSelect,    sizeof(kSelect) / sizeof(Note)},
  {kBack,      sizeof(kBack) / sizeof(Note)},
  {kMove,      sizeof(kMove) / sizeof(Note)},
  {kKey,       sizeof(kKey) / sizeof(Note)},
  {kScanStart, sizeof(kScanStart) / sizeof(Note)},
  {kScanDone,  sizeof(kScanDone) / sizeof(Note)},
  {kRadar,     sizeof(kRadar) / sizeof(Note)},
  {kDetect,    sizeof(kDetect) / sizeof(Note)},
  {kCard,      sizeof(kCard) / sizeof(Note)},
  {kCapture,   sizeof(kCapture) / sizeof(Note)},
  {kJam,       sizeof(kJam) / sizeof(Note)},
  {kIrSend,    sizeof(kIrSend) / sizeof(Note)},
  {kGpsFix,    sizeof(kGpsFix) / sizeof(Note)},
  {kSuccess,   sizeof(kSuccess) / sizeof(Note)},
  {kError,     sizeof(kError) / sizeof(Note)},
  {kSend,      sizeof(kSend) / sizeof(Note)},
  {kToggleOn,  sizeof(kToggleOn) / sizeof(Note)},
  {kToggleOff, sizeof(kToggleOff) / sizeof(Note)},
};

QueueHandle_t s_queue = nullptr;
volatile bool s_attached = false;
volatile uint32_t s_generation = 0;  // bumped by soundStop()
volatile int s_playingFx = -1;  // Mark 1.28: fx currently playing, -1 idle

struct Req { uint8_t fx; uint32_t gen; };

void silence() {
  if (s_attached) ledcWrite(BUZZER_PIN, 0);
}

void soundTask(void*) {
  Req req;
  for (;;) {
    if (xQueueReceive(s_queue, &req, portMAX_DELAY) != pdTRUE) continue;
    if (req.gen != s_generation) { silence(); continue; }
    if (req.fx >= sizeof(kFx) / sizeof(FxDef)) continue;
    const FxDef& def = kFx[req.fx];
    s_playingFx = req.fx;
    for (uint8_t i = 0; i < def.count; i++) {
      // Speaker toggled off / stop requested mid-effect: cut now.
      if (req.gen != s_generation || !settings().speakerEnabled) break;
      const Note& n = def.notes[i];
      silence();  // articulation gap; also kills any 50% duty spike
      if (n.hz > 0 && s_attached) {
        ledcWriteTone(BUZZER_PIN, n.hz);       // retune timer (forces 512)
        // Volume slider scales duty; 100% = full 50% square wave.
        const uint32_t vol = settings().volumePercent > 100
                                 ? 100 : settings().volumePercent;
        ledcWrite(BUZZER_PIN, (uint32_t)n.duty * vol / 100u);
      }
      vTaskDelay(pdMS_TO_TICKS(n.ms));
      silence();  // guaranteed off after every note, UI state aside
    }
    silence();
    s_playingFx = -1;
    vTaskDelay(pdMS_TO_TICKS(8));  // Mark 1.28 was 25ms stagger = perceived sound lag
  }
}

}  // namespace
#endif  // SOUND_HW

void soundInit() {
#if SOUND_HW
  if (s_queue) return;
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);  // defined silent input for the amp
  // Attach once, here in setup (heap fresh), never lazily in a feature.
  // Explicit channel 5: backlight PWM owns channel 0 / its own timer,
  // so tone retunes can never disturb brightness (and vice versa).
  s_attached = ledcAttachChannel(BUZZER_PIN, 2000, 10, 5);
  if (!s_attached) return; // reaudit 27: no queue/task on a dead attach; retry next init
  ledcWrite(BUZZER_PIN, 0);
  s_queue = xQueueCreate(6, sizeof(Req));
  if (!s_queue) return;
  if (xTaskCreate(soundTask, "soundTask", 3072, nullptr, 3, nullptr) != pdPASS) {
    vQueueDelete(s_queue); // reaudit 27: checked; leave init retryable, not half-up
    s_queue = nullptr;
  }
#endif
}

void soundPlay(SoundFx fx) {
#if SOUND_HW
  if (!s_queue || !s_attached || !settings().speakerEnabled) return; // reaudit 27
  /* Mark 1.28: UI effects preempt. Before, Select queued behind a
   * Move/Select backlog (drop only at >=2 waiting) so the sound for a
   * tap arrived late = "laggy sound". Bump generation to cut the
   * current UI effect at its next note boundary and clear the queue;
   * important effects (Boot/Detect/Card/Success/Error) never preempt
   * and are never cut by a UI tick... except generation bump cuts
   * whatever is playing. So only preempt when the new fx is UI and
   * queue is non-empty or a UI fx is playing (tracked below). */
  // Mark 1.31: Toggle/ScanStart are UI-class (preempt a Move tick
  // cleanly = one audible effect per click, no muddle).
  auto isUi = [](int f) {
    return f == (int)SoundFx::Select || f == (int)SoundFx::Back ||
           f == (int)SoundFx::Move || f == (int)SoundFx::Key ||
           f == (int)SoundFx::ToggleOn || f == (int)SoundFx::ToggleOff ||
           f == (int)SoundFx::ScanStart;
  };
  const bool uiFx = isUi((int)fx);
  const int playing = s_playingFx;
  const bool playingUi = isUi(playing);
  static uint32_t s_lastClickMs = 0; // central Move/Back timestamp
  static uint32_t s_lastBackMs = 0;
  static uint32_t s_uiStartMs = 0;
  const uint32_t nowMs = millis();
  // Dedupe doubles: generic Select right after a central nav click,
  // and Back from both centre-edge and exit-latch for one press.
  // Mark 1.33: windows only swallow same-press doubles (<~25 ms);
  // a real fast Select/Back tap after a Move must still click.
  if (fx == SoundFx::Select && nowMs - s_lastClickMs < 25) return;
  if (fx == SoundFx::Back && nowMs - s_lastBackMs < 25) return; // reaudit 27: 25 ms dedupe
  if (fx == SoundFx::Move || fx == SoundFx::Back) s_lastClickMs = nowMs;
  if (fx == SoundFx::Back) s_lastBackMs = nowMs;
  if (uiFx) s_uiStartMs = nowMs;
  if (uiFx && (playingUi || playing == (int)SoundFx::Boot)) {
    // Mark 1.33: a click is never queued behind the 2.4 s boot effect
    s_generation++; xQueueReset(s_queue); // cut UI/Boot, never Detect/Card
  } else if (!uiFx && (playing == (int)SoundFx::Boot ||
                        (playingUi && nowMs - s_uiStartMs >= 80))) {
    // reaudit 27: important fx (Error/Success/Detect/...) also preempt
    // the 2.4 s Boot effect instead of queueing behind it.
    s_generation++; xQueueReset(s_queue); // important preempts Boot/UI tick
  } else if (!uiFx && uxQueueMessagesWaiting(s_queue) >= 3) {
    return;
  }
  // UI click is never cut by a non-UI effect within 80ms (above:
  // it queues behind instead of preempting).
  Req req{(uint8_t)fx, s_generation};
  if (xQueueSend(s_queue, &req, 0) != pdTRUE && uiFx) {
    xQueueReset(s_queue); // full of stale ticks: make room for the click
    (void)xQueueSend(s_queue, &req, 0);
  }
#else
  (void)fx;
#endif
}

void soundStop() {
#if SOUND_HW
  s_generation++;
  if (s_queue) {
    Req req{0xFF, s_generation};
    xQueueSend(s_queue, &req, 0);
  }
  // Note: pin itself is silenced by the task within one note length;
  // no LEDC write from this (caller) task, single-owner rule.
#endif
}
