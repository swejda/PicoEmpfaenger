
#define RX_PIN 16

#define BUFFER_SIZE 256
#define BUFFER_MASK (BUFFER_SIZE - 1)

volatile unsigned long pulseBuffer[BUFFER_SIZE];
volatile uint16_t head = 0;
volatile uint16_t tail = 0;

volatile unsigned long highStartTime = 0;

// ------------------------------------------------
// Interrupt: HIGH-Impulse messen und puffern
// ------------------------------------------------

void handleEdge() {
  unsigned long now = micros();

  if (digitalRead(RX_PIN) == HIGH) {
    highStartTime = now;
  } else {
    unsigned long duration = now - highStartTime;

    if (duration >= 100 && duration <= 5000) {
      uint16_t next = (head + 1) & BUFFER_MASK;

      if (next != tail) {
        pulseBuffer[head] = duration;
        head = next;
      }
    }
  }
}

// ------------------------------------------------
// CRC8
// ------------------------------------------------

uint8_t calculateCRC8(uint8_t *data, uint8_t length) {
  uint8_t crc = 0xFF;

  for (uint8_t i = 0; i < length; i++) {
    crc ^= data[i];

    for (uint8_t b = 0; b < 8; b++) {
      if (crc & 0x80) {
        crc = (crc << 1) ^ 0x31;
      } else {
        crc <<= 1;
      }
    }
  }

  return crc;
}

// ------------------------------------------------
// Paket auswerten
// ------------------------------------------------

void decodePacket(uint8_t *packet) {

  uint8_t crc = calculateCRC8(packet, 7);

  //Serial.println();
  //Serial.println("===== EMPFANGENES PAKET =====");

  Serial.print("Sensor-ID: ");
  Serial.print(packet[0]);

  if (crc != packet[7]) {
    Serial.println("CRC FEHLER!");
    Serial.print("Empfangen: ");
    Serial.println(packet[7], HEX);
    Serial.print("Berechnet: ");
    Serial.println(crc, HEX);
    return;
  }

  int16_t tempRaw =
    ((uint16_t)packet[1] << 8) | packet[2];

  uint16_t humidityRaw =
    ((uint16_t)packet[3] << 8) | packet[4];

  uint16_t batteryRaw =
    ((uint16_t)packet[5] << 8) | packet[6];

  Serial.print(" | Temperatur: ");
  Serial.print(tempRaw / 100.0);
  Serial.print(" C");

  Serial.print(" | Luftfeuchtigkeit: ");
  Serial.print(humidityRaw / 100.0);
  Serial.print(" %");

  Serial.print(" | Batterie: ");
  Serial.print(batteryRaw / 1000.0);
  Serial.println(" V");

  //Serial.println("CRC OK");
  //Serial.println("=============================");
}

// ------------------------------------------------
// Datenbits sammeln
// ------------------------------------------------

uint8_t packet[8];
uint8_t bitCount = 0;
bool receiving = false;

void processPulse(unsigned long duration) {

  // Synchronimpuls erkennen
  if (duration >= 1800 && duration <= 2200) {
    receiving = true;
    bitCount = 0;

    for (uint8_t i = 0; i < 8; i++) {
      packet[i] = 0;
    }

    return;
  }

  if (!receiving) return;

  uint8_t bitValue;

  if (duration >= 300 && duration <= 550) {
    bitValue = 0;
  }
  else if (duration >= 650 && duration <= 1000) {
    bitValue = 1;
  }
  else {
    receiving = false;
    return;
  }

  packet[bitCount / 8] <<= 1;
  packet[bitCount / 8] |= bitValue;

  bitCount++;

  if (bitCount == 64) {
    receiving = false;
    decodePacket(packet);
  }
}

// ------------------------------------------------
// Setup
// ------------------------------------------------

void setup() {
  Serial.begin(115200);

  unsigned long start = millis();

  while (!Serial && millis() - start < 10000) {
    delay(10);
  }

  pinMode(RX_PIN, INPUT);

  attachInterrupt(
    digitalPinToInterrupt(RX_PIN),
    handleEdge,
    CHANGE
  );

  Serial.println();
  Serial.println("Pico W 433 MHz Datendecoder gestartet");
  Serial.println("Warte auf Sensordaten ...");
}

// ------------------------------------------------
// Loop
// ------------------------------------------------

void loop() {

  unsigned long duration;
  bool available = false;

  noInterrupts();

  if (tail != head) {
    duration = pulseBuffer[tail];
    tail = (tail + 1) & BUFFER_MASK;
    available = true;
  }

  interrupts();

  if (available) {
    processPulse(duration);
  }
}
