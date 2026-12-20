#include <Arduino.h>
#include <SPI.h>
#include <RadioLib.h>

// ==================================================
// USER SETTINGS
// ==================================================

#define DEBUG       0
#define USBSerial Serial

// ==================================================
// STM32F103C8T6 CONNECTIONS
// ==================================================

#define RADIO_NSS   PA4
#define RADIO_BUSY  PA3
#define RADIO_NRST  PB0
#define RADIO_IRQ   PA0

#define LED1_PIN PB13
#define LED2_PIN PB12

#define LED_ON  LOW
#define LED_OFF HIGH

// UART für Stratux über GPIO PA10/PA9
HardwareSerial GPIOSerial(PA10, PA9);

// USB-Serial für Debug-Ausgaben
// Serial = USB CDC / USB Serial

// ==================================================
// ADS-B / 1090 MHz OOK
// ==================================================

#define RX_FREQUENCY  1090.0
#define RX_BITRATE    2000.0
#define RX_BANDWIDTH  3076.0

// ==================================================
// RADIOLIB
// ==================================================

LR2021 radio = new Module(
    RADIO_NSS,
    RADIO_IRQ,
    RADIO_NRST,
    RADIO_BUSY
);

ADSBClient adsb(&radio);

// ==================================================
// GLOBAL VARIABLES
// ==================================================

volatile bool receivedFlag = false;
bool radioReady = false;

ADSBFrame frame;

char hexId[RADIOLIB_ADSB_HEX_ID_LEN];
char callsign[RADIOLIB_ADSB_CALLSIGN_LEN];

ADSBAircraftCategory category;

int altitude;
float latitude;
float longitude;
bool altitudeGnss;

unsigned long led2OffTime = 0;
bool led2Active = false;

#define LED2_ON_TIME 100

// ==================================================
// MODE-S CRC STATISTICS
// ==================================================

uint32_t df11Good = 0;
uint32_t df11Bad  = 0;
uint32_t df17Good = 0;
uint32_t df17Bad  = 0;

uint32_t crcChecked = 0;

// ==================================================
// RADIO INTERRUPT CALLBACK
// ==================================================

void setFlag(void)
{
    receivedFlag = true;
}

// ==================================================
// MODE-S CRC-24
// ==================================================

uint32_t calculateModeSCRC(const uint8_t* data, uint8_t length)
{
    uint32_t crc = 0;

    for (uint8_t i = 0; i < length; i++) {

        crc ^= (uint32_t)data[i] << 16;

        for (uint8_t bit = 0; bit < 8; bit++) {

            crc <<= 1;

            if (crc & 0x1000000) {
                crc ^= 0xFFF409;
            }
        }
    }

    return crc & 0xFFFFFF;
}


// ==================================================
// DEBUG: DECODED ADS-B FRAME
// ==================================================

void printDecodedFrame()
{
#if DEBUG

    int16_t state;

    USBSerial.println();
    USBSerial.println("# ---------- ADS-B ----------");

    USBSerial.print("# DF: ");
    USBSerial.println(frame.downlinkFormat);

    USBSerial.print("# CA: ");
    USBSerial.println(frame.capability);

    USBSerial.print("# Message type: ");
    USBSerial.println((int)frame.messageType);

    // ICAO address
    state = adsb.parseHexId(&frame, hexId);

    if (state == RADIOLIB_ERR_NONE) {

        USBSerial.print("# ICAO: ");
        USBSerial.println(hexId);
    }

    // Message-specific decoding
    switch (frame.messageType) {

        case ADSBMessageType::AIRCRAFT_ID:

            state = adsb.parseCallsign(
                &frame,
                callsign,
                &category
            );

            if (state == RADIOLIB_ERR_NONE) {

                USBSerial.print("# Callsign: ");
                USBSerial.println(callsign);

                USBSerial.print("# Category: ");
                USBSerial.println((int)category);
            }

            break;

        case ADSBMessageType::AIRBORNE_POS_ALT_BARO:
        case ADSBMessageType::AIRBORNE_POS_ALT_GNSS:

            state = adsb.parseAirbornePosition(
                &frame,
                &altitude,
                &latitude,
                &longitude,
                &altitudeGnss
            );

            if (state == RADIOLIB_ERR_NONE) {

                USBSerial.print("# Altitude: ");
                USBSerial.print(altitude);

                if (altitudeGnss) {
                    USBSerial.println(" m (GNSS)");
                } else {
                    USBSerial.println(" ft (barometric)");
                }

                USBSerial.print("# Latitude: ");
                USBSerial.println(latitude, 6);

                USBSerial.print("# Longitude: ");
                USBSerial.println(longitude, 6);

            } else {

                USBSerial.print("# Position decode error: ");
                USBSerial.println(state);
            }

            break;

        default:
            break;
    }

    USBSerial.println("# ---------------------------");

#endif
}

// ==================================================
// START ADS-B RECEPTION
// ==================================================

bool startADSBRx()
{
    int16_t state = radio.startReceive();

#if DEBUG
    USBSerial.print("# RX start status: ");
    USBSerial.println(state);
#endif

    if (state != RADIOLIB_ERR_NONE) {

#if DEBUG
        USBSerial.println("# RX START FAILED");
#endif

        return false;
    }

    return true;
}

// ==================================================
// RADIO INITIALIZATION
// ==================================================

bool initRadio()
{
    // Initialize SPI
    SPI.begin();

    // Route LR2021 interrupts to DIO8
    radio.irqDioNum = 8;

    // OOK configuration
    ConfigOOK_t config;

    config.frequency = RX_FREQUENCY;
    config.bitRate = RX_BITRATE;
    config.receiverBandwidth = RX_BANDWIDTH;

#if DEBUG
    USBSerial.println("# Initializing OOK...");
#endif

    int16_t state = radio.beginOOK(config);

#if DEBUG
    USBSerial.print("# OOK init status: ");
    USBSerial.println(state);
#endif

    if (state != RADIOLIB_ERR_NONE) {

#if DEBUG
        USBSerial.println("# OOK INIT FAILED");
#endif

        return false;
    }

#if DEBUG
    USBSerial.println("# OOK INIT OK");
#endif

    // Initialize ADS-B decoder
    state = adsb.begin();

#if DEBUG
    USBSerial.print("# ADS-B init status: ");
    USBSerial.println(state);
#endif

    if (state != RADIOLIB_ERR_NONE) {

#if DEBUG
        USBSerial.println("# ADS-B INIT FAILED");
#endif

        return false;
    }

    // Enable boosted receiver gain
    state = radio.setRxBoostedGainMode(7);

    if (state != RADIOLIB_ERR_NONE) {

#if DEBUG
        USBSerial.print("# Boosted gain error: ");
        USBSerial.println(state);
#endif

        return false;
    }

    // Configure CRC
    state = radio.setCRC(0, 0, 0x1FFF409UL, false);

    if (state != RADIOLIB_ERR_NONE) {

#if DEBUG
        USBSerial.print("# CRC configuration error: ");
        USBSerial.println(state);
#endif

        return false;
    }

    // Configure OOK detector
    state = radio.ookDetector();

    if (state != RADIOLIB_ERR_NONE) {

#if DEBUG
        USBSerial.print("# OOK detector error: ");
        USBSerial.println(state);
#endif

        return false;
    }

    // Fixed packet length: 11 bytes
    state = radio.fixedPacketLengthMode(14);

    if (state != RADIOLIB_ERR_NONE) {

#if DEBUG
        USBSerial.print("# Packet length error: ");
        USBSerial.println(state);
#endif

        return false;
    }

    // Set receiver gain
    state = radio.setGain(13);

    if (state != RADIOLIB_ERR_NONE) {

#if DEBUG
        USBSerial.print("# Gain error: ");
        USBSerial.println(state);
#endif

        return false;
    }

    // Calculate OOK detection threshold
    float threshold = radio.getRSSI(false) + 10;

#if DEBUG
    USBSerial.print("# OOK threshold: ");
    USBSerial.println(threshold, 1);
#endif

    state = radio.setOokDetectionThreshold(threshold);

    if (state != RADIOLIB_ERR_NONE) {

#if DEBUG
        USBSerial.print("# Threshold error: ");
        USBSerial.println(state);
#endif

        return false;
    }

    // Register packet received callback
    radio.setPacketReceivedAction(setFlag);

#if DEBUG
    USBSerial.println("# Radio configuration OK");
#endif

    return true;
}

// ==================================================
// SETUP
// ==================================================

void setup()
{
    // LEDs
    pinMode(LED1_PIN, OUTPUT);
    pinMode(LED2_PIN, OUTPUT);

    digitalWrite(LED1_PIN, LED_OFF);
    digitalWrite(LED2_PIN, LED_OFF);

    USBSerial.begin(115200);    // USB-UART
    GPIOSerial.begin(38400);    // GPIO-UART: AVR-Daten an Stratux
    delay(1000);

#if DEBUG
    USBSerial.println();
    USBSerial.println("# E80_ADSB_RL");
    USBSerial.println("# LR2021 RadioLib 7.8.1");
    USBSerial.println("# ADS-B 1090 MHz OOK receiver");
#endif

    // Initialize radio
    if (!initRadio()) {

#if DEBUG
        USBSerial.println("# INITIALIZATION FAILED");
#endif

        return;
    }

    // Start reception
    if (!startADSBRx()) {
        return;
    }

    radioReady = true;

#if DEBUG
    USBSerial.println("# ADS-B RX ACTIVE");
#endif
}

// ==================================================
// MAIN LOOP
// ==================================================


void loop()
{
    // LED2 unabhängig vom ADS-B-Empfang ausschalten
    if (led2Active && (long)(millis() - led2OffTime) >= 0) {
        digitalWrite(LED2_PIN, LED_OFF);
        led2Active = false;
    }

    if (!receivedFlag || !radioReady) {
        return;
    }

    receivedFlag = false;

    uint8_t buffer[14] = {0};

    size_t packetLength = radio.getPacketLength();

    if (packetLength == 0 || packetLength > sizeof(buffer)) {
#if DEBUG
        USBSerial.print("# Invalid packet length: ");
        USBSerial.println(packetLength);
#endif
        startADSBRx();
        return;
    }

    float packetRSSI = radio.getRSSI();
    int16_t state = radio.readData(buffer, packetLength);

    if (state != RADIOLIB_ERR_NONE &&
        state != RADIOLIB_ERR_CRC_MISMATCH) {
#if DEBUG
        USBSerial.print("# Read error: ");
        USBSerial.println(state);
#endif
        startADSBRx();
        return;
    }

    // Mode-S Downlink Format bestimmen
    uint8_t df = buffer[0] >> 3;

    // DF0-15: 56 Bit / 7 Bytes
    // DF16-31: 112 Bit / 14 Bytes
    size_t outputLength = (df < 16) ? 7 : 14;

    // Prüfen, ob der empfangene Frame lang genug ist
    if (packetLength < outputLength) {
#if DEBUG
        USBSerial.print("# Frame too short for DF");
        USBSerial.println(df);
#endif
        startADSBRx();
        return;
    }

    // ==================================================
    // MODE-S CRC CHECK (nur Statistik, keine Filterung)
    // ==================================================

    if (df == 17) {

        uint32_t syndrome = calculateModeSCRC(buffer, 14);

        if (syndrome == 0) {
            df17Good++;
        } else {
            df17Bad++;

#if DEBUG
            USBSerial.print("# DF17 CRC ERROR: ");
            USBSerial.println(syndrome, HEX);
#endif
        }

        crcChecked++;
    }
    else if (df == 11) {

        uint32_t expectedCRC = calculateModeSCRC(buffer, 4);

        uint32_t receivedParity =
            ((uint32_t)buffer[4] << 16) |
            ((uint32_t)buffer[5] << 8) |
            buffer[6];

        uint32_t difference = receivedParity ^ expectedCRC;

        if (difference <= 0x7F) {
            df11Good++;
        } else {
            df11Bad++;

#if DEBUG
            USBSerial.print("# DF11 CRC ERROR: ");
            USBSerial.println(difference, HEX);
#endif
        }

        crcChecked++;
    }

    // Statistik nach jeweils 100 geprüften Frames
    if (crcChecked >= 100) {

#if DEBUG
        USBSerial.println();
        USBSerial.println("# ===== MODE-S CRC STATISTICS =====");

        USBSerial.print("# DF11 OK: ");
        USBSerial.print(df11Good);
        USBSerial.print("  ERROR: ");
        USBSerial.println(df11Bad);

        USBSerial.print("# DF17 OK: ");
        USBSerial.print(df17Good);
        USBSerial.print("  ERROR: ");
        USBSerial.println(df17Bad);

        USBSerial.println("# =================================");
        USBSerial.println();
#endif

        crcChecked = 0;
    }

    // ==================================================
    // AVR ROHDATEN AUSGEBEN - UNVERÄNDERT
    // ==================================================

    GPIOSerial.print("*");

    for (size_t i = 0; i < outputLength; i++) {
        if (buffer[i] < 0x10) {
            GPIOSerial.print("0");
        }

        GPIOSerial.print(buffer[i], HEX);
    }

    GPIOSerial.print(";ss=");
    GPIOSerial.print(packetRSSI, 1);
    GPIOSerial.println(";");

    digitalWrite(LED2_PIN, LED_ON);
    led2Active = true;
    led2OffTime = millis() + 100;

    startADSBRx();
}
