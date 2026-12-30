// CHUNITHM air sensor -> native SEGA IO4 (USB HID).
// Board: ATmega32U4 with native USB (Leonardo, or 5V/16MHz Pro Micro).
// VID/PID must be 0CA3:0021, see boards.local.txt.
#include <HID.h>
#include <Adafruit_NeoPixel.h>

// ---------------- user configuration ----------------
// Sensor signals in beam order. 18, 19, 20 are the pins labelled A0, A1, A2.
const uint8_t BEAM_PIN[6] = {18, 8, 19, 9, 20, 10};
// Level a pin reads when the beam is BLOCKED. Verify with debug mode.
const uint8_t BEAM_BLOCKED_LEVEL = HIGH;
// Keep a beam "blocked" this long after it clears (anti-jitter). 0 = off.
const uint8_t RELEASE_HOLD_MS = 4;
// WS2811 LED data for each air tower.
const uint8_t PIN_LEFT = 5, PIN_RIGHT = 6;
const uint16_t LEDS_PER_TOWER = 9;
const neoPixelType LED_TYPE = NEO_RGB + NEO_KHZ800;  // try NEO_KHZ400 if garbled
const uint8_t REPORT_INTERVAL_MS = 8;  // same as the TASOLLER firmware
// ----------------------------------------------------

const uint16_t BTN_TEST = 1 << 9, BTN_SERVICE = 1 << 6;
// Which player word and bit each beam uses (same as segatools chusanhook).
const uint8_t BEAM_PLAYER[6] = {0, 1, 0, 1, 0, 1};
const uint8_t BEAM_BIT[6]    = {13, 13, 12, 12, 11, 11};

// Same layout as the TASOLLER custom firmware's IO4 descriptor.
static const uint8_t IO4_DESC[] PROGMEM = {
  0x05, 0x01, 0x09, 0x04, 0xA1, 0x01,       // Generic Desktop, Joystick
  0x85, 0x01,                               //  Report ID 1 (input)
  0x09, 0x01, 0xA1, 0x00,                   //  Pointer, physical collection
  0x09, 0x30, 0x09, 0x31, 0x09, 0x30, 0x09, 0x31,
  0x09, 0x30, 0x09, 0x31, 0x09, 0x30, 0x09, 0x31,  // 8 ADC
  0x09, 0x33, 0x09, 0x34, 0x09, 0x33, 0x09, 0x34,  // 4 rotary
  0x09, 0x36, 0x09, 0x36,                   //  2 coin chutes
  0x15, 0x00, 0x27, 0xFE, 0xFF, 0x00, 0x00,
  0x35, 0x00, 0x47, 0xFE, 0xFF, 0x00, 0x00,
  0x95, 0x0E, 0x75, 0x10, 0x81, 0x02,       //  14 x 16 bit
  0xC0,
  0x05, 0x02, 0x05, 0x09, 0x19, 0x01, 0x29, 0x30,  // 48 button/status bits
  0x15, 0x00, 0x25, 0x01, 0x45, 0x01, 0x75, 0x01, 0x95, 0x30, 0x81, 0x02,
  0x09, 0x00, 0x75, 0x08, 0x95, 0x1D, 0x81, 0x01,  // 29 bytes padding
  0x06, 0xA0, 0xFF, 0x09, 0x00,             //  Vendor page
  0x85, 0x10, 0xA1, 0x01, 0x09, 0x00,       //  Report ID 0x10 (output)
  0x15, 0x00, 0x26, 0xFF, 0x00,
  0x75, 0x08, 0x95, 0x3F, 0x91, 0x02,       //  63 bytes
  0xC0,
  0xC0
};

// The game identifies the board by this string. It has to be the name of the HID
// interface itself (as in the TASOLLER firmware). The spaces are intentional.
const uint8_t IO4_STRING_INDEX = 4;   // 1-3 are used by the Arduino core
static const char IO4_NAME[] PROGMEM =
  "I/O CONTROL BD;15257   ;01;90;1831;6679A;00;"
  "GOUT=14_ADIN=8,E_ROTIN=4_COININ=2_SWIN=2,E_UQ1=41,6;";

volatile uint8_t systemStatus = 0;
volatile uint8_t ledR = 0, ledG = 0, ledB = 0;
volatile bool ledDirty = true, sendNow = false;

// Called from the USB interrupt: only update variables here.
void handleCommand(const uint8_t *r, uint8_t len) {
  if (len < 2 || r[0] != 0x10) return;
  const uint8_t *d = r + 2;
  switch (r[1]) {
    case 0x01: systemStatus |= 0x10; sendNow = true; break;  // comm timeout
    case 0x02: systemStatus |= 0x20; sendNow = true; break;  // sampling count
    case 0x03: systemStatus &= 0x0F; sendNow = true; break;  // clear status
    case 0x41: {                                             // tower lights
      if (len < 9) return;
      uint16_t scale = d[1] ? d[1] : 256;
      ledB = (d[0] & 0x20) ? (d[4] * scale) >> 8 : 0;
      ledR = (d[0] & 0x10) ? (d[5] * scale) >> 8 : 0;
      ledG = (d[0] & 0x08) ? (d[6] * scale) >> 8 : 0;
      ledDirty = true;
      break;
    }
  }
}

class IO4Device : public PluggableUSBModule {
public:
  IO4Device() : PluggableUSBModule(1, 1, epType) {
    epType[0] = EP_TYPE_INTERRUPT_IN;
    PluggableUSB().plug(this);
  }
  // Writes the endpoint FIFO directly: USB_Send() would follow every 64 byte
  // report with an empty packet, and can block for up to 250 ms.
  bool send(const uint8_t *report) {
    if (!USBDevice.configured()) return false;
    bool sent = false;
    uint8_t sreg = SREG;
    noInterrupts();
    UENUM = pluggedEndpoint;
    if (UEINTX & (1 << RWAL)) {       // a bank is free
      for (uint8_t i = 0; i < 64; i++) UEDATX = report[i];
      UEINTX = 0x3A;                  // hand the packet to the USB hardware
      sent = true;
    }
    SREG = sreg;
    return sent;
  }
protected:
  int getInterface(uint8_t *interfaceCount) {
    *interfaceCount += 1;
    HIDDescriptor desc = {
      D_INTERFACE(pluggedInterface, 1, USB_DEVICE_CLASS_HUMAN_INTERFACE, 0, 0),
      D_HIDREPORT(sizeof(IO4_DESC)),
      D_ENDPOINT(USB_ENDPOINT_IN(pluggedEndpoint), USB_ENDPOINT_TYPE_INTERRUPT, 64, 1)
    };
    desc.hid.iInterface = IO4_STRING_INDEX;
    return USB_SendControl(0, &desc, sizeof(desc));
  }
  int getDescriptor(USBSetup &setup) {
    if (setup.wValueH == 3 && setup.wValueL == IO4_STRING_INDEX) {   // string
      const uint8_t len = sizeof(IO4_NAME) - 1;
      uint8_t s[2 + 2 * len];
      s[0] = sizeof(s);
      s[1] = 3;
      for (uint8_t i = 0; i < len; i++) {
        s[2 + 2 * i] = pgm_read_byte(IO4_NAME + i);
        s[3 + 2 * i] = 0;
      }
      return USB_SendControl(0, s, sizeof(s));
    }
    if (setup.bmRequestType != REQUEST_DEVICETOHOST_STANDARD_INTERFACE) return 0;
    if (setup.wValueH != HID_REPORT_DESCRIPTOR_TYPE) return 0;
    if (setup.wIndex != pluggedInterface) return 0;
    return USB_SendControl(TRANSFER_PGM, IO4_DESC, sizeof(IO4_DESC));
  }
  bool setup(USBSetup &setup) {
    if (setup.wIndex != pluggedInterface) return false;
    if (setup.bmRequestType != REQUEST_HOSTTODEVICE_CLASS_INTERFACE) return false;
    if (setup.bRequest == HID_SET_REPORT) {
      uint8_t buf[64];
      uint8_t len = setup.wLength > 64 ? 64 : setup.wLength;
      USB_RecvControl(buf, len);
      handleCommand(buf, len);
      return true;
    }
    return setup.bRequest == HID_SET_IDLE || setup.bRequest == HID_SET_PROTOCOL;
  }
private:
  uint8_t epType[1];
};

IO4Device io4;
Adafruit_NeoPixel leftTower(LEDS_PER_TOWER, PIN_LEFT, LED_TYPE);
Adafruit_NeoPixel rightTower(LEDS_PER_TOWER, PIN_RIGHT, LED_TYPE);

uint8_t keys = 0;          // bit0 test, bit1 service, bit2 coin
uint32_t lastKeyMsg = 0;
uint16_t coins = 0;
bool debugMode = false;

// Serial: 0x80|bits = keyboard helper state, 'd' = toggle debug output
void readSerial() {
  while (Serial.available()) {
    uint8_t c = Serial.read();
    if (c == 'd') debugMode = !debugMode;
    else if (c >= 0x80) {
      uint8_t next = c & 0x07;
      if ((next & ~keys) & 0x04) coins++;
      keys = next;
      lastKeyMsg = millis();
    }
  }
  if (millis() - lastKeyMsg > 500) keys = 0;  // helper closed: release all
}

uint8_t readBeams() {   // bit set = blocked
  static uint32_t lastBlocked[6];
  static uint8_t state = 0;
  uint32_t now = millis();
  for (uint8_t i = 0; i < 6; i++) {
    if (digitalRead(BEAM_PIN[i]) == BEAM_BLOCKED_LEVEL) {
      state |= 1 << i;
      lastBlocked[i] = now;
    } else if (now - lastBlocked[i] >= RELEASE_HOLD_MS) {
      state &= ~(1 << i);
    }
  }
  return state;
}

void showTowers(uint8_t r, uint8_t g, uint8_t b) {
  leftTower.fill(leftTower.Color(r, g, b));
  rightTower.fill(rightTower.Color(r, g, b));
  leftTower.show();
  rightTower.show();
}

void sendReport(uint8_t beams) {
  uint8_t r[64] = {0};
  r[0] = 0x01;
  uint16_t b[2] = {0, 0};
  for (uint8_t i = 0; i < 6; i++)   // IO4 bit is SET while the beam is CLEAR
    if (!(beams & (1 << i))) b[BEAM_PLAYER[i]] |= (uint16_t)1 << BEAM_BIT[i];
  if (keys & 0x01) b[0] |= BTN_TEST;
  if (keys & 0x02) b[0] |= BTN_SERVICE;
  r[25] = coins >> 8;               // coin chute 1
  r[26] = coins & 0xFF;
  r[29] = b[0] & 0xFF; r[30] = b[0] >> 8;
  r[31] = b[1] & 0xFF; r[32] = b[1] >> 8;
  r[33] = systemStatus;
  io4.send(r);
}

void setup() {
  for (uint8_t i = 0; i < 6; i++) pinMode(BEAM_PIN[i], INPUT_PULLUP);
  leftTower.begin();
  rightTower.begin();
  Serial.begin(115200);
}

void loop() {
  static uint32_t lastReport = 0, lastDebug = 0, lastLed = 0;
  readSerial();
  if (!Serial.dtr()) debugMode = false;  // printing to a closed port can stall
  uint8_t beams = readBeams();

  // also refresh twice a second, in case 12V came up after the Arduino
  if (ledDirty || millis() - lastLed >= 500) {
    lastLed = millis();
    noInterrupts();
    uint8_t r = ledR, g = ledG, b = ledB;
    ledDirty = false;
    interrupts();
    showTowers(r, g, b);
  }

  if (sendNow || millis() - lastReport >= REPORT_INTERVAL_MS) {
    sendNow = false;
    lastReport = millis();
    sendReport(beams);
  }

  if (debugMode && millis() - lastDebug >= 200) {
    lastDebug = millis();
    Serial.print(F("raw pins (BEAM_PIN order): "));
    for (uint8_t i = 0; i < 6; i++) Serial.print(digitalRead(BEAM_PIN[i]));
    Serial.print(F("  blocked mask: "));
    Serial.println(beams, BIN);
  }
}
