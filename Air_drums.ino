// Air Drums - TWO sticks on one ESP32 (no camera)
// Stick 1 (left hand):  MPU6050 on Wire,  SDA = GPIO 21, SCL = GPIO 22
// Stick 2 (right hand): MPU6050 on Wire1, SDA = GPIO 32, SCL = GPIO 33
// Both sensors: VCC -> 3V3, GND -> GND (each stick has its own SDA and SCL wires)
// Bytes sent to Processing (use AirDrumsTwo):
//   stick 1: 1 = snare, 2 = hi-hat (steep), 3 = tom (leftward swing)
//   stick 2: 11 = high tom, 12 = crash (steep), 13 = low tom (leftward swing)

#include <Arduino.h>
#include <Wire.h>

#define MPU_ADDR 0x68

const int NUM = 2;
TwoWire* bus[NUM] = {&Wire, &Wire1};

// ---- axis settings per stick: 0 = x, 1 = y, 2 = z (same as your working one-stick code) ----
const int   STICK_AX[NUM]    = {1, 1};        // accelerometer axis along the stick
const int   UP_AX[NUM]       = {2, 2};        // accelerometer axis pointing up when the stick is level
const int   GYRO_AX[NUM]     = {0, 0};        // gyro axis that spikes when you strike down
const float STRIKE_SIGN[NUM] = {-1.0, -1.0};  // -1.0 if lifting triggers and striking does not
const float PITCH_SIGN[NUM]  = {1.0, 1.0};    // -1.0 if pointing the stick up does not give steep
const float SIDE_SIGN[NUM]   = {1.0, 1.0};    // -1.0 if the other direction gives the leftward sound

// byte to send: BYTES[stick][band], band 0 = normal, 1 = leftward swing, 2 = steep
const int BYTES[NUM][3] = { {1, 3, 2}, {11, 13, 12} };

// ---- tuning (same as before) ----
const float SWING_DPS = 250;
const float STOP_RATIO = 0.5;
const unsigned long COOLDOWN = 150;
const float HIT_G = 1.7;
const float JUMP_G = 0.6;
const float HAT_ABOVE = 20;
const float SIDE_DPS = 120;
const float CALM_LOW = 0.75;
const float CALM_HIGH = 1.1;

struct Stick {
  bool ok;
  float lastMag;
  bool armed;
  bool swinging;
  float peak;
  float sidePeak;
  float pitchSm;
  unsigned long lastHit;
};
Stick st[NUM];

bool readSensor(TwoWire* w, float a[3], float g[3]) {
  w->beginTransmission(MPU_ADDR);
  w->write(0x3B);
  if (w->endTransmission(false) != 0) return false;
  if (w->requestFrom(MPU_ADDR, 14) != 14) return false;
  for (int i = 0; i < 3; i++) {
    int16_t hi = w->read();
    int16_t lo = w->read();
    a[i] = (int16_t)((hi << 8) | lo) / 16384.0;
  }
  w->read(); w->read();                      // temperature, not used
  for (int i = 0; i < 3; i++) {
    int16_t hi = w->read();
    int16_t lo = w->read();
    g[i] = (int16_t)((hi << 8) | lo) / 16.4;
  }
  return true;
}

bool startSensor(TwoWire* w) {
  w->beginTransmission(MPU_ADDR);
  w->write(0x6B);
  w->write(0);
  bool ok = (w->endTransmission() == 0);
  w->beginTransmission(MPU_ADDR);
  w->write(0x1B);
  w->write(0x18);                            // gyro +/-2000 dps
  w->endTransmission();
  return ok;
}

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  Wire.setClock(100000);
  Wire1.begin(32, 33);
  Wire1.setClock(100000);
  for (int i = 0; i < NUM; i++) {
    st[i].ok = startSensor(bus[i]);
    st[i].lastMag = 1;
    st[i].armed = true;
  }
}

void processStick(int i) {
  Stick& k = st[i];
  if (!k.ok) return;

  float a[3], g[3];
  if (!readSensor(bus[i], a, g)) return;

  int side = 3 - STICK_AX[i] - UP_AX[i];
  float mag = sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);

  // update the pitch only while the stick is calm
  if (mag > CALM_LOW && mag < CALM_HIGH) {
    float pitch = atan2(PITCH_SIGN[i] * a[STICK_AX[i]], sqrt(a[side] * a[side] + a[UP_AX[i]] * a[UP_AX[i]])) * 180.0 / PI;
    k.pitchSm = 0.7 * k.pitchSm + 0.3 * pitch;
  }

  float s = STRIKE_SIGN[i] * g[GYRO_AX[i]];
  bool hit = false;

  // 1) air strike: a fast swing in the strike direction, then it slows down
  if (s > SWING_DPS) {
    k.swinging = true;
    if (s > k.peak) k.peak = s;
    float sd = SIDE_SIGN[i] * g[UP_AX[i]];
    if (fabs(sd) > fabs(k.sidePeak)) k.sidePeak = sd;
  } else if (k.swinging && s < k.peak * STOP_RATIO) {
    hit = true;
    k.swinging = false;
    k.peak = 0;
  }
  if (s < 0) { k.swinging = false; k.peak = 0; k.sidePeak = 0; }

  // 2) impact on a hard surface
  if (mag < 1.3) k.armed = true;
  if (k.armed && mag - k.lastMag > JUMP_G && mag > HIT_G) {
    hit = true;
    k.armed = false;
  }

  if (hit && millis() - k.lastHit > COOLDOWN) {
    k.lastHit = millis();
    float sideSwing = k.sidePeak;
    k.sidePeak = 0;
    int band = (k.pitchSm > HAT_ABOVE) ? 2 : (sideSwing > SIDE_DPS) ? 1 : 0;
    Serial.write(BYTES[i][band]);
  }
  k.lastMag = mag;
}

void loop() {
  for (int i = 0; i < NUM; i++) processStick(i);
}