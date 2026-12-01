// Teste isolado do leitor RFID: acende o LED RGB onboard (verde) por 1s
// quando le um cartao. Nao faz parte do firmware do totem -- ver
// env:teste_rfid no platformio.ini.
//   pio run -e teste_rfid -t upload && pio device monitor -e teste_rfid
//
// Antes de esperar cartao, o teste conversa com o chip e diz se ele esta
// respondendo (VersionReg). Sem isso "nao le nada" nao distingue chip morto
// de chip vivo sem cartao por perto -- eram a mesma saida vazia.

#include <Arduino.h>
#include <SPI.h>
#include <MFRC522.h>

#include "credenciais/pinos.h"

// Pinos do barramento SPI. Sao os defaults da variante esp32s3 (SS=10,
// MOSI=11, MISO=13, SCK=12), passados na mao de proposito: SPI.begin() sem
// argumentos esconde de qual fiacao o teste depende.
static const int8_t PIN_SCK  = 12;
static const int8_t PIN_MISO = 13;
static const int8_t PIN_MOSI = 11;

static MFRC522 rfid(PIN_RFID_CS, PIN_RFID_RST);

static const uint32_t INTERVALO_STATUS_MS = 3000;
static uint32_t ultimoStatus = 0;

/// Le o VersionReg e explica o que o valor significa. true = chip respondendo.
static bool chipResponde(bool silencioso) {
  const byte versao = rfid.PCD_ReadRegister(MFRC522::VersionReg);

  if (versao == 0x00 || versao == 0xFF) {
    if (!silencioso) {
      Serial.printf("VersionReg = 0x%02X -> SEM RESPOSTA do chip.\n", versao);
      Serial.println("  0x00/0xFF e o que se le quando o SPI nao fecha: ou o");
      Serial.println("  MFRC522 nao tem alimentacao, ou um fio esta no lugar errado.");
      Serial.println("  Conferir, nesta ordem:");
      Serial.println("   1. 3V3 do modulo em 3V3 (em 5V o MFRC522 queima)");
      Serial.println("   2. GND do modulo no GND da placa (terra comum)");
      Serial.printf("   3. SDA/SS -> GPIO%d, RST -> GPIO%d\n", PIN_RFID_CS, PIN_RFID_RST);
      Serial.printf("   4. SCK -> GPIO%d, MOSI -> GPIO%d, MISO -> GPIO%d\n",
                    PIN_SCK, PIN_MOSI, PIN_MISO);
      Serial.println("   5. MISO e o unico que o modulo *dirige*: se so ele");
      Serial.println("      estiver solto, da exatamente este 0x00.");
    }
    return false;
  }

  if (!silencioso) {
    const char *modelo = versao == 0x91 ? "MFRC522 v1.0"
                       : versao == 0x92 ? "MFRC522 v2.0"
                                        : "clone/nao catalogado (costuma funcionar)";
    Serial.printf("VersionReg = 0x%02X -> %s, chip respondendo.\n", versao, modelo);
    Serial.printf("Ganho da antena = 0x%02X\n", rfid.PCD_GetAntennaGain());
  }
  return true;
}

void setup() {
  Serial.begin(115200);

  // USB CDC: o host leva um instante para abrir a porta depois do reset, e o
  // que for impresso antes disso se perde. Espera limitada -- sem monitor
  // aberto o teste tem que rodar igual (o LED abaixo e a prova de vida).
  const uint32_t limite = millis() + 2000;
  while (!Serial && millis() < limite) delay(10);
  delay(200);

  // Pisca azul uma vez: diz "o firmware subiu" mesmo que o Serial esteja mudo.
  rgbLedWrite(RGB_BUILTIN, 0, 0, 32);
  delay(300);
  rgbLedWrite(RGB_BUILTIN, 0, 0, 0);

  Serial.println();
  Serial.println("=== Teste RFID (MFRC522) ===");
  Serial.printf("CS=GPIO%d RST=GPIO%d | SCK=GPIO%d MISO=GPIO%d MOSI=GPIO%d\n",
                PIN_RFID_CS, PIN_RFID_RST, PIN_SCK, PIN_MISO, PIN_MOSI);

  // O painel e-ink divide este SPI e aqui ninguem o inicializa: deixa o CS
  // dele em HIGH (inativo) para ele nao atrapalhar o barramento durante o
  // teste. No firmware do totem quem faz isso e o GxEPD2.
  pinMode(PIN_EPD_CS, OUTPUT);
  digitalWrite(PIN_EPD_CS, HIGH);

  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, PIN_RFID_CS);
  rfid.PCD_Init();
  delay(50);              // o PCD_Init faz reset; da tempo de ele voltar

  if (!chipResponde(false)) {
    Serial.println("Parando aqui: sem chip nao ha como ler cartao.");
    Serial.println("Corrija a fiacao e reinicie a placa (ou reflashe).");
  } else {
    Serial.println("Aproxime um cartao ou pulseira...");
  }
}

void loop() {
  // Enquanto nao aparece cartao, reconfirma o chip de vez em quando: fio mal
  // encaixado aparece aqui como 0x00 no meio da execucao.
  if (millis() - ultimoStatus >= INTERVALO_STATUS_MS) {
    ultimoStatus = millis();
    if (!chipResponde(true)) {
      Serial.println("Chip parou de responder (VersionReg 0x00/0xFF) -- fio solto?");
      rgbLedWrite(RGB_BUILTIN, 32, 0, 0);   // vermelho: sem chip
      delay(200);
      rgbLedWrite(RGB_BUILTIN, 0, 0, 0);
      return;
    }
  }

  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return;

  Serial.print("Leu UID: ");
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) Serial.print("0");
    Serial.print(rfid.uid.uidByte[i], HEX);
    Serial.print(" ");
  }
  Serial.println();

  rgbLedWrite(RGB_BUILTIN, 0, 64, 0);  // verde por 1s
  delay(1000);
  rgbLedWrite(RGB_BUILTIN, 0, 0, 0);

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}
