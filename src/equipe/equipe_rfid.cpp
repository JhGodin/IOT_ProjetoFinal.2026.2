#include "equipe_rfid.h"

#include <SPI.h>
#include <MFRC522.h>

#include "../credenciais/pinos.h"

static MFRC522 rfid(PIN_RFID_CS, PIN_RFID_RST);

// Flash verde confirmando a leitura, igual ao do teste_rfid.cpp: diz, no
// firmware de verdade, que o MFRC522 leu algo nesta leitura -- sem precisar
// trocar pro env de teste isolado pra saber se o problema e a leitura em si.
static const uint32_t LED_MS = 1000;
static uint32_t ledDesde = 0;
static bool     ledAceso = false;

void rfidBegin() {
  SPI.begin();
  rfid.PCD_Init();
}

void rfidLoop() {
  // millis() - ledDesde (e nao millis() > ledDesde + LED_MS): mesma conta dos
  // timeouts dos totens, imune ao rollover de millis().
  if (!ledAceso || millis() - ledDesde < LED_MS) return;
  rgbLedWrite(RGB_BUILTIN, 0, 0, 0);
  ledAceso = false;
}

bool rfidLerUID(String &uid) {
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return false;

  uid = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (i > 0) uid += " ";
    if (rfid.uid.uidByte[i] < 0x10) uid += "0";
    uid += String(rfid.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();

  // Acende e marca a hora; quem apaga e rfidLoop(). Um delay() aqui travaria
  // por 1s o loop inteiro do totem (MQTT e botao incluidos) a cada leitura,
  // justo no meio do fluxo.
  rgbLedWrite(RGB_BUILTIN, 0, 64, 0);
  ledDesde = millis();
  ledAceso = true;

  return true;
}
