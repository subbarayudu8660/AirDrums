// Air Drums - TWO sticks (no camera)
// Stick 1: 1 = snare, 2 = hi-hat, 3 = tom        Stick 2: 11 = high tom, 12 = crash, 13 = low tom
// Close the VS Code Serial Monitor before running.
// Test without the sticks: click the window, then press 1 2 3 (stick 1) or q w e (stick 2).

import processing.serial.*;
import processing.sound.*;

String PORT_NAME = "/dev/cu.usbserial-110";   // your ESP32 port

String[] NAMES = {"SNARE", "HI-HAT", "TOM", "HIGH TOM", "CRASH", "LOW TOM"};
String[] FILES = {"snare.wav", "hihat.wav", "tom.wav", "tom_hi.wav", "crash.wav", "tom_lo.wav"};
final int VOICES = 4;
SoundFile[][] snd = new SoundFile[6][VOICES];
int[] nextVoice = new int[6];

Serial port;
int ignoreUntil = 0;
int[] lastSound = {-1, -1};          // last sound played by stick 1 and stick 2
int[] lastTime = {-10000, -10000};

void setup() {
  size(800, 300);
  for (int s = 0; s < 6; s++) {
    for (int v = 0; v < VOICES; v++) {
      snd[s][v] = new SoundFile(this, FILES[s]);
    }
  }
  printArray(Serial.list());
  try {
    port = new Serial(this, PORT_NAME, 115200);
    ignoreUntil = millis() + 3000;
  } catch (Exception e) {
    println("Could not open " + PORT_NAME + " (keys still work)");
  }
}

// stick 0 or 1, sound = index into NAMES / FILES
void play(int stick, int sound) {
  snd[sound][nextVoice[sound]].play();
  nextVoice[sound] = (nextVoice[sound] + 1) % VOICES;
  lastSound[stick] = sound;
  lastTime[stick] = millis();
}

void draw() {
  background(20);
  for (int k = 0; k < 2; k++) {
    float cx = (k + 0.5) * width / 2.0;
    float fade = constrain(1.0 - (millis() - lastTime[k]) / 400.0, 0, 1);
    noStroke();
    fill(k == 0 ? color(255, 140, 60) : color(80, 170, 255), 255 * fade);
    ellipse(cx, height / 2.0, 80 + 140 * fade, 80 + 140 * fade);
    fill(255);
    textAlign(CENTER, CENTER);
    textSize(16);
    text(k == 0 ? "STICK 1" : "STICK 2", cx, 25);
    textSize(34);
    text(lastSound[k] >= 0 ? NAMES[lastSound[k]] : "", cx, height / 2.0);
  }
  fill(150);
  textSize(14);
  textAlign(CENTER, CENTER);
  text(port == null ? "No serial port - keys 1 2 3 / q w e still work" : "Waiting for hits...", width / 2.0, height - 20);
}

// runs as soon as the ESP32 sends a byte
void serialEvent(Serial p) {
  while (p.available() > 0) {
    int b = p.read();
    if (millis() < ignoreUntil) continue;
    if (b == 1) play(0, 0);        // stick 1 snare
    else if (b == 2) play(0, 1);   // stick 1 hi-hat
    else if (b == 3) play(0, 2);   // stick 1 tom
    else if (b == 11) play(1, 3);  // stick 2 high tom
    else if (b == 12) play(1, 4);  // stick 2 crash
    else if (b == 13) play(1, 5);  // stick 2 low tom
  }
}

void keyPressed() {
  if (key == '1') play(0, 0);
  if (key == '2') play(0, 1);
  if (key == '3') play(0, 2);
  if (key == 'q') play(1, 3);
  if (key == 'w') play(1, 4);
  if (key == 'e') play(1, 5);
}
