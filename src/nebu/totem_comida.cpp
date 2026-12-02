#include "totem_comida.h"

#include <GFButton.h>

#include "aviso.h"
#include "equipe.h"
#include "../equipe/equipe_mqtt.h"
#include "../credenciais/pinos.h"
#include "telas.h"

// Tempo que o QR fica na tela. Tem que dar para abrir a câmera e escanear sem
// pressa, e ser curto o bastante para a fila andar — o pedido continua vivo no
// celular depois que o totem volta para a tela inicial.
static const uint32_t TEMPO_QR_MS = 60000;

static ComidaEstado estado      = ComidaEstado::EsperandoRFID;
static uint32_t     estadoDesde = 0;
static String       linkQR;
static String       nome;

// Construído na 1a chamada (já dentro do setup()), não na inicialização
// estática: o construtor do GFButton chama pinMode(), que antes do boot do
// core Arduino é comportamento indefinido.
static GFButton &botao() {
  static GFButton b(PIN_BOTAO);
  return b;
}

static void desenha() {
  switch (estado) {
    case ComidaEstado::EsperandoRFID: telaComidaPassaRFID();        break;
    case ComidaEstado::MostrandoQR:   telaComidaCardapio(linkQR, nome); break;
  }
}

static void entra(ComidaEstado novo) {
  estado      = novo;
  estadoDesde = millis();
  desenha();
}

static bool passou(uint32_t ms) {
  return millis() - estadoDesde >= ms;
}

void totemComidaBegin() {
  botao();   // configura o pino agora, dentro do setup()
  entra(ComidaEstado::EsperandoRFID);
}

void totemComidaLoop() {
  botao().process();

  if (avisoTrata()) {
    equipeMqttAceitarRfid(false);
    return;
  }
  if (avisoAcabou()) desenha();

  equipeMqttAceitarRfid(estado == ComidaEstado::EsperandoRFID);

  switch (estado) {
    case ComidaEstado::EsperandoRFID: {
      // Uma única ida-e-volta MQTT pra nome+link (dois round-trips
      // encadeados seriam dois pontos de falha pra uma coisa só). Comida não
      // precisa de dívida, então não precisa de lerUsuario().
      String novoNome, novoLink;
      if (!buscarComida(novoNome, novoLink)) break;

      if (!novoLink.length()) {
        Serial.println("Sem link de cardapio");
        break;
      }

      linkQR = novoLink;
      nome = novoNome;
      entra(ComidaEstado::MostrandoQR);
      break;
    }

    case ComidaEstado::MostrandoQR: {
      // O botão é o "já escaneei, próximo": quem acabou de fotografar o QR
      // não precisa esperar o minuto inteiro pra fila andar.
      if (botao().wasPressed() || passou(TEMPO_QR_MS)) {
        // Não interessa se a pessoa já terminou o pedido: daqui em diante é
        // ela e o servidor. O totem libera a vez.
        linkQR = String();
        nome = String();
        entra(ComidaEstado::EsperandoRFID);
      }
      break;
    }
  }
}
