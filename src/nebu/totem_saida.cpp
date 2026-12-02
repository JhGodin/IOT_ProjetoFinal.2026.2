#include "totem_saida.h"

#include <GFButton.h>

#include "aviso.h"
#include "equipe.h"
#include "equipe/equipe_mqtt.h"
#include "../credenciais/pinos.h"
#include "telas.h"

static const uint32_t TIMEOUT_PAGAMENTO_MS = 120000;
static const uint32_t TIMEOUT_DESPEDIDA_MS = 30000;
// A volta inteira cabe aqui: publicar o pedido, o servidor criar a cobranca no
// gateway (chamada HTTP, a parte lenta) e os dois topicos voltarem. 10 s nao
// davam, e um timeout curto demais nao falha de forma visivel -- so deixa a
// tela parada em "Passe seu RFID" como se nada tivesse sido lido.
static const uint32_t TIMEOUT_QR_CODE_MS = 25000;
static const int ID_TOTEM = 1;

static SaidaEstado estado = SaidaEstado::AguardandoRFID;
static uint32_t estadoDesde = 0;
static GFButton &botao()
{
  static GFButton b(PIN_BOTAO);
  return b;
}

// Pessoa sendo atendida agora. Só vale em MostrandoPix e Despedida.
static User userAtual;
static String pixAtual;
static String pagamentoAtual;

static void desenha()
{
  switch (estado)
  {
  case SaidaEstado::AguardandoRFID:
    telaSaidaPassaRFID();
    break;
  case SaidaEstado::MostrandoPix:
    telaSaidaPix(pixAtual);
    break;
  case SaidaEstado::Despedida:
    telaSaidaAdeus(userAtual.name);
    break;
  }
}

static void entra(SaidaEstado novo)
{
  estado = novo;
  estadoDesde = millis();
  desenha();
}

static bool passou(uint32_t ms)
{
  return millis() - estadoDesde >= ms;
}

void totemSaidaBegin()
{
  botao();
  entra(SaidaEstado::AguardandoRFID);
}

void totemSaidaLoop()
{
  botao().process();

  if (avisoTrata())
  {
    equipeMqttAceitarRfid(false);
    return;
  }
  if (avisoAcabou())
    desenha();

  equipeMqttAceitarRfid(estado == SaidaEstado::AguardandoRFID);

  switch (estado)
  {
  case SaidaEstado::AguardandoRFID:
  {
    User user;
    if (!lerUsuario(user))
      break; // nenhum chip agora: volta no próximo loop

    userAtual = user;
    pixAtual = "";
    pagamentoAtual = "";

    // Quem não consumiu nada não tem o que pagar: pedir uma cobrança de
    // R$ 0,00 só faria o gateway recusar, e aí nenhum QR voltaria e a pessoa
    // ficaria presa na tela de "Passe seu RFID" sem poder sair.
    if (userAtual.divida <= 0) {
      Serial.println("Saída: " + userAtual.name + " não deve nada");
      entra(SaidaEstado::Despedida);
      break;
    }

    const String valor(userAtual.divida, 2);

    if (!equipeMqttEnviarPedidoPix(valor, userAtual.cpfCnpj, userAtual.name,
                                   ID_TOTEM))
      break;
    if (!equipeMqttAguardarQrCode(ID_TOTEM, TIMEOUT_QR_CODE_MS, pixAtual,
                                  pagamentoAtual))
      break; // servidor não respondeu (QR e/ou paymentID): tenta de novo

    Serial.println("Saída: " + userAtual.name + " deve " + valor);
    entra(SaidaEstado::MostrandoPix);
    break;
  }

  case SaidaEstado::MostrandoPix:
  {
    if (pagamentoConfirmado(pagamentoAtual))
    {
      // Marca somente os consumos incluidos nesta cobranca. Pedidos feitos
      // depois da leitura do RFID continuam pendentes para a proxima visita.
      if (!equipeMqttAvisarDividaPaga(userAtual.uid, pagamentoAtual,
                                      userAtual.ultimoConsumoId))
        Serial.println("ATENÇÃO: pagou mas não deu pra avisar o servidor, "
                       "dívida de " + userAtual.uid + " continua no banco");
      entra(SaidaEstado::Despedida);
    }
    else if (botao().wasPressed() || passou(TIMEOUT_PAGAMENTO_MS))
    {
      // DECISÃO DA EQUIPE: por ora só libera o totem e a dívida continua na
      // pulseira. Se a saída tiver catraca, isso aqui tem que avisar alguém.
      Serial.println("Pagamento não recebido: liberando o totem");
      pixAtual = "";
      pagamentoAtual = "";
      entra(SaidaEstado::AguardandoRFID);
    }
    break;
  }

  case SaidaEstado::Despedida:
  {
    if (botao().wasPressed() || passou(TIMEOUT_DESPEDIDA_MS))
    {
      entra(SaidaEstado::AguardandoRFID);
    }
    break;
  }
  }
}
