#include "sound.h"
#include "SettingsStore.h"
#include "shared.h"

/* Mark 1.26: Bruce Mark 22-proven pattern for this exact board/amp:
 * dedicated tone task + queue created once in setup, LEDC attach-once
 * (10-bit), ledcWriteTone retune + ledcWrite duty after it, never
 * detach, never delay() on a caller, no second LEDC owner.
 * Duty is capped far below the 50% square-wave maximum (512/1023):
 * the SC8002B amp + mini speaker is a ~0.3-0.5 W load, and Mark 1.25
 * left tones running inside feature loops (poll stop starved), which
 * held that load on continuously until freeze/brownout restart.
 * Frequencies stay in the 220 Hz-2.7 kHz band where the little
 * speaker is efficient; above ~3 kHz output falls off fast. */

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
  uint16_t duty;  // 10-bit, capped <= 120 (~12%)
};

constexpr uint16_t kDutySoft = 55;  // Mark 1.27 lower: amp current margin
constexpr uint16_t kDutyMed  = 85;
constexpr uint16_t kDutyFull = 120;  // cap ~12%: never near 512 (50%)

/* Distinct effect per place: pitch, rhythm AND duty differ, so each
 * action is recognisable by ear (Mark 1.27, Nabin: "same everywhere,
 * no vibe"). Frequencies 330 Hz-2.7 kHz (small-speaker band), duty
 * capped ~12% and notes short with silence gaps: average amp current
 * stays a fraction of the Mark 1.25 continuous-buzzer load, and no
 * effect coincides with radio TX bursts at full duty. */
const Note kBoot[] = {  // Mark 1.30: hacking intro, total 2400ms = skull
  // animation length (10 frames x 120ms x 2), so sound and skull
  // start together and finish together (was ~595ms, ended mid-skull).
  {523, 120, kDutySoft}, {784, 120, kDutySoft}, {1046, 120, kDutyMed},
  {1568, 120, kDutyMed}, {0, 120, 0}, {2093, 120, kDutyMed},
  {1568, 120, kDutySoft}, {2093, 120, kDutyMed}, {2637, 120, kDutyFull},
  {0, 120, 0}, {1318, 120, kDutySoft}, {1568, 120, kDutyMed},
  {2093, 120, kDutyMed}, {1568, 120, kDutySoft}, {1046, 120, kDutySoft},
  {1568, 120, kDutyMed}, {2093, 120, kDutyFull}, {2637, 240, kDutyFull},
  {2093, 120, kDutyMed},
};  // 18x120 + 240 = 2400ms
const Note kSelect[]    = {{1318, 22, kDutyMed}, {1975, 40, kDutyMed}}; // Mark 1.28 snappier
const Note kBack[]      = {{1568, 22, kDutyMed}, {1046, 42, kDutySoft}};
const Note kMove[]      = {{880, 15, kDutySoft}};
const Note kKey[]       = {{2349, 12, kDutySoft}};
const Note kScanStart[] = {  // upward sweep
  {784, 45, kDutySoft}, {1046, 45, kDutySoft},
  {1318, 45, kDutyMed}, {1760, 75, kDutyMed},
};
const Note kScanDone[]  = {  // downward sweep + resolve
  {1760, 40, kDutyMed}, {1318, 40, kDutyMed},
  {1046, 40, kDutySoft}, {1568, 90, kDutyFull},
};
const Note kRadar[]     = {{1568, 35, kDutyFull}, {0, 70, 0}, {1568, 30, kDutySoft}};  // ping + echo
const Note kDetect[]    = {{2637, 35, kDutyFull}, {0, 25, 0}, {2637, 50, kDutyFull}};
const Note kCard[]      = {{1046, 35, kDutyMed}, {1318, 35, kDutyMed}, {1568, 70, kDutyFull}};
const Note kCapture[]   = {{2093, 25, kDutyFull}, {0, 20, 0}, {1318, 45, kDutyMed}};
const Note kJam[]       = {{392, 60, kDutyMed}, {0, 30, 0}, {392, 60, kDutyMed}, {0, 30, 0}, {523, 80, kDutyMed}};
const Note kIrSend[]    = {{2637, 30, kDutyMed}, {1975, 30, kDutyMed}, {1318, 50, kDutySoft}};
const Note kGpsFix[]    = {{784, 50, kDutySoft}, {1046, 50, kDutyMed}, {1568, 100, kDutyFull}};
const Note kSuccess[]   = {
  {1046, 45, kDutyMed}, {1318, 45, kDutyMed},
  {1568, 45, kDutyMed}, {2093, 100, kDutyFull},
};
const Note kError[]     = {{392, 90, kDutyMed}, {0, 30, 0}, {330, 130, kDutyMed}};
const Note kSend[]      = {{1568, 35, kDutyMed}, {2349, 35, kDutyMed}, {1568, 60, kDutyMed}};
const Note kToggleOn[]  = {{1046, 35, kDutySoft}, {1568, 55, kDutySoft}};
const Note kToggleOff[] = {{1568, 30, kDutySoft}, {1046, 30, kDutySoft}, {784, 70, kDutySoft}}; // Mark 1.29 distinct from Back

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
        // Mark 1.33: boot caps also cap amp duty (first weak boot too)
        const uint16_t duty = (powerCapsActive() && n.duty > kDutySoft)
                                  ? kDutySoft : n.duty;
        ledcWrite(BUZZER_PIN, duty);           // apply capped duty at once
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
