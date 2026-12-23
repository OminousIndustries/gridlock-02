#include "pad.h"
#import <CoreHaptics/CoreHaptics.h>
#import <GameController/GameController.h>

static GCController *now;
static CHHapticEngine *motor;
static CHHapticEngine *start(GCController *c) {
  CHHapticEngine *e = [c.haptics createEngineWithLocality:GCHapticsLocalityDefault];
  e.autoShutdownEnabled = YES;
  e.resetHandler = ^{ motor = nil; };
  return [e startAndReturnError:nil] ? e : nil;
}
bool padRead(PadState &s) {
  s = PadState();
  GCController *c = GCController.current;
  if (!c.extendedGamepad) {
    c = nil;
    for (GCController *q in GCController.controllers)
      if (q.extendedGamepad) c = q;
  }
  if (c != now) now = c, motor = nil;
  GCExtendedGamepad *g = c.extendedGamepad;
  if (!g) return false;
  s.on = true;
  s.lx = g.leftThumbstick.xAxis.value;
  s.ly = g.leftThumbstick.yAxis.value;
  s.rx = g.rightThumbstick.xAxis.value;
  s.ry = g.rightThumbstick.yAxis.value;
  s.lt = g.leftTrigger.value;
  s.rt = g.rightTrigger.value;
  GCControllerButtonInput *b[PB_N] = {g.buttonA, g.buttonB, g.buttonX, g.buttonY, g.leftShoulder, g.rightShoulder, g.leftThumbstickButton, g.rightThumbstickButton,
                                      g.dpad.up, g.dpad.down, g.dpad.left, g.dpad.right, g.buttonOptions, g.buttonMenu};
  for (int i = 0; i < PB_N; i++) s.b[i] = b[i].pressed;
  return true;
}
void padRumble(float low, float high, float secs) {
  if (!now.haptics || (low <= 0 && high <= 0)) return;
  if (!motor) motor = start(now);
  if (!motor) return;
  const float k = low > high ? low : high;
  CHHapticEventParameter *a = [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticIntensity value:k > 1 ? 1 : k],
                         *b = [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticSharpness value:high / (low + high)];
  CHHapticEvent *e = [[CHHapticEvent alloc] initWithEventType:CHHapticEventTypeHapticContinuous parameters:@[ a, b ] relativeTime:0 duration:secs];
  CHHapticPattern *p = [[CHHapticPattern alloc] initWithEvents:@[ e ] parameters:@[] error:nil];
  id<CHHapticPatternPlayer> q = p ? [motor createPlayerWithPattern:p error:nil] : nil;
  if (![q startAtTime:0 error:nil]) motor = nil;  // the controller went to sleep: a new engine next time
}
