// Synchronize the native AC block with ESPHome. Replace AC_BLOCK_UUID before use.
// I1 mode, I2 fan, I3 airflow, I4 target, I5 raw ESP mode.
// I6: desired ESP mode from native AC (includes its power state).
// O1: allow commands. O2: one-shot mode command. O3: mode payload.
int api(char *command, float value, int numeric)
{
  char url[180];
  char *reply;
  int ok = 0;
  int tenths = (int)(value * 10 + 0.5);
  if (numeric == 2) sprintf(url, "dev/sps/io/AC_BLOCK_UUID/%s/%d.%d", command, tenths / 10, tenths % 10);
  else if (numeric == 1) sprintf(url, "dev/sps/io/AC_BLOCK_UUID/%s/%d", command, (int)value);
  else sprintf(url, "dev/sps/io/AC_BLOCK_UUID/%s", command);
  if (numeric == 2) setoutputtext(2, url);
  reply = localwebservice(url);
  if (reply != 0) {
    setoutputtext(1, reply);
    if (strstr(reply, "Code=\"200\"") != 0 || strstr(reply, "code=\"200\"") != 0) ok = 1;
    free(reply);
  } else setoutputtext(1, "Local API returned no response");
  return ok;
}
int lastMode = -1, lastFan = -1, lastAir = -1, lastRaw = -1;
float lastTarget = -1;
int mode, fan, air, raw, ok, changed;
int lastWanted = -1, wanted, expectedMode;
float target;
setoutput(0, 0);
setoutput(1, 0);
setoutput(2, 0);
setoutputtext(0, "Waiting for ESP feedback");
sleep(1000);
while (1) {
  raw = getinput(4);
  if (raw < 1 || raw > 6) {
    setoutput(0, 0);
    lastRaw = -1;
    lastWanted = -1;
    setoutput(1, 0);
    setoutputtext(0, "ESP offline - commands blocked");
    sleep(1000);
  } else {
    mode = getinput(0); fan = getinput(1); air = getinput(2); target = getinput(3);
    changed = lastRaw < 0 || raw != lastRaw || mode != lastMode || fan != lastFan || air != lastAir || target != lastTarget;
    if (changed) {
      setoutput(0, 0);
      setoutput(1, 0);
      sleep(100);
      // Read again after the PLC has propagated the complete HTTP snapshot.
      raw = getinput(4);
      mode = getinput(0); fan = getinput(1); air = getinput(2); target = getinput(3);
      expectedMode = 1;
      if (raw == 3) expectedMode = 3;
      if (raw == 4) expectedMode = 2;
      if (raw == 5) expectedMode = 5;
      if (raw == 6) expectedMode = 4;
      if (raw < 1 || raw > 6 || mode != expectedMode) {
        lastRaw = -1; lastWanted = -1;
        sleep(50);
        continue;
      }
      ok = 1;
      if (raw > 1 && (lastRaw < 0 || mode != lastMode))
        if (!api("setMode", mode, 1)) ok = 0;
      if (fan > 0 && (lastRaw < 0 || fan != lastFan))
        if (!api("setFan", fan, 1)) ok = 0;
      if (lastRaw < 0 || air != lastAir)
        if (!api("setAirDir", air, 1)) ok = 0;
      if (target >= 16 && target <= 32 && (lastRaw < 0 || target != lastTarget))
        if (!api("setTarget", target, 2)) ok = 0;
      // Fan/mode commands can turn the block on; restore actual power last.
      if (raw == 1) { if (!api("off", 0, 0)) ok = 0; }
      else { if (!api("on", 0, 0)) ok = 0; }
      sleep(200);
      if (ok) {
        lastMode = mode; lastFan = fan; lastAir = air;
        lastTarget = target; lastRaw = raw;
        // API feedback is not a user command. Consume its resulting mode.
        lastWanted = (int)getinput(5);
        setoutputtext(0, "Feedback synchronized");
        setoutput(0, 1);
      } else {
        lastRaw = -1;
        lastWanted = -1;
        setoutputtext(0, "Local API failed - commands blocked");
      }
    }
    // Send mode/power only once for an actual change from the application.
    if (lastWanted >= 1) {
      wanted = (int)getinput(5);
      if (wanted >= 1 && wanted <= 6 && wanted != lastWanted) {
        lastWanted = wanted;
        setoutput(2, wanted);
        setoutput(1, 1);
        sleep(100);
        setoutput(1, 0);
      }
    }
    sleep(50);
  }
}
