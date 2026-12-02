#pragma once

#include <Arduino.h>

// ---------------------------------------------------------------------------
// WiFi + MQTT, compartilhado pelos quatro papéis de totem. Não toca em
// telas/display — só dados. Ver o contrato de tópicos no plano de
// integração (equipe.h / README do time): servidor ainda não implementa o
// lado dele, então toda chamada aqui cai em timeout até isso existir — e
// timeout aqui é o mesmo "estado normal" que o stub antigo já tratava.
// ---------------------------------------------------------------------------

// Tópicos já em produção (ESP_login.cpp / sites.py).
#define TOPICO_RFID               "totem/rfid"
// UID recebido pelo totem; separado de totem/rfid, que ele publica ao servidor.
#define TOPICO_RFID_ENTRADA       "rfid"
// Aviso do organizador para ESTE totem. O tópico depende do papel escolhido no
// boot (totem/entrada/aviso, totem/saida/aviso, ...), então quem o monta é o
// equipeMqttDefinirPapel(). Endereçado por tipo, e não pelo id da tabela
// "totens": todo totem se registra com o "id":1 de enfeite, e só existe um de
// cada tipo por vez (ver main.cpp).
#define FORMATO_TOPICO_AVISO      "totem/%s/aviso"
// Anuncio do totem pra sites.py gravar em "totens" (ver main.cpp). Sem
// resposta -- não é o contrato de usuario/pix/cardapio, é só cadastro.
#define TOPICO_TOTEM_REGISTRO     "totem/registro"

// Tópicos novos deste contrato — AINDA SEM SERVIDOR DO OUTRO LADO.
#define TOPICO_USUARIO_PEDIDO     "totem/usuario/pedido"
#define TOPICO_USUARIO_RESPOSTA   "totem/usuario/resposta"
#define TOPICO_PIX_PEDIDO         "totem/pix/pedido"
#define TOPICO_PAGAMENTO_RECEBIDO "paymentReceived"
// Publicado junto com paymentQrCode/<id_totem> (mesmo instante, topico
// separado): String crua "pay_..." -- nao faz parte do payload do QR.
#define TOPICO_PAYMENT_ID         "totem/paymentID"
#define TOPICO_CARDAPIO_PEDIDO    "totem/cardapio/pedido"
#define TOPICO_CARDAPIO_RESPOSTA  "totem/cardapio/resposta"
// Avisa o sites.py que a cobranca foi quitada, para marcar os consumos pagos.
// Nao confundir com paymentReceived, que vem do gateway, nao do totem.
#define TOPICO_DIVIDA_PAGA        "totem/divida/paga"

/// O papel só é conhecido depois do boot/configuração (ver main.cpp), então
/// o client ID do MQTT não pode mais vir de TOTEM_PAPEL em build_flags.
/// Chamar com "entrada"/"saida"/"comida"/"palco" ANTES de equipeMqttBegin().
void equipeMqttDefinirPapel(const char *papel);

void equipeMqttBegin();

/// Chamar a cada volta do loop do totem. Não bloqueia: só mantém a conexão
/// e processa mensagens pendentes.
void equipeMqttLoop();

bool equipeMqttPronto();

bool equipeMqttPublicar(const char *topico, const String &payload);

/// Consome uma única vez o último UID recebido em rfid.
bool equipeMqttLerRfid(String &uid);

/// Descarta o UID MQTT pendente quando uma leitura física tem prioridade.
void equipeMqttDescartarRfid();

/// Aceita RFID MQTT apenas enquanto o totem aguarda uma leitura.
/// Desativar também descarta qualquer UID pendente.
void equipeMqttAceitarRfid(bool aceitar);

/// Consome uma única vez o último aviso recebido em totem/<papel>/aviso.
/// Devolve o payload cru ("titulo\ncorpo", ou vazio quando o organizador
/// cancelou); traduzir isso em avisoMostra/avisoLimpa é do main.cpp, pra
/// equipe/ não passar a depender de telas/display.
bool equipeMqttLerAviso(String &payload);

/// Monta o JSON do pedido PIX e o envia uma única vez para totem/pix/pedido.
/// `cpfCnpj` vai como String de propósito: convertê-lo para número come os
/// zeros à esquerda, e um CPF começando em 0 sairia com 10 dígitos.
bool equipeMqttEnviarPedidoPix(const String &value, const String &cpfCnpj,
                               const String &nome, int idTotem);

/// Aguarda duas mensagens cruas (nao-JSON) publicadas juntas pelo fluxo que
/// cria a cobranca: o "copia e cola" do PIX em paymentQrCode/<id_totem> e o
/// ID da cobranca (pay_...) em totem/paymentID. Só devolve true com os dois.
bool equipeMqttAguardarQrCode(int idTotem, uint32_t timeoutMs, String &qrCode,
                             String &idPagamento);

/// true uma unica vez quando paymentReceived trouxer PAYMENT_RECEIVED para o
/// mesmo payment.id que este totem esta aguardando.
bool equipeMqttPagamentoConfirmado(const String &idPagamento);

/// Envia UID, ID do pagamento e limite dos consumos da cobranca confirmada.
bool equipeMqttAvisarDividaPaga(const String &uid, const String &idPagamento,
                               uint32_t ultimoConsumoId);

/// Publica {"uid":"<uid>"} no tópico de pedido indicado.
bool equipeMqttPedir(const char *topicoPedido, const String &uid);

/// Espera até `timeoutMs` por uma resposta em `topicoResposta` cujo campo
/// "uid" bata com `uid` (ignora respostas de outros totens no mesmo tópico
/// compartilhado). Bombeia a conexão MQTT internamente, então bloqueia até
/// o timeout — aceitável porque só é chamada quando um chip acabou de ser
/// lido, não a cada volta ociosa do loop.
bool equipeMqttAguardar(const char *topicoResposta, const String &uid,
                         uint32_t timeoutMs, String &jsonRecebido);

/// Extrai um campo de um JSON raso de um nível só ("chave":"valor" ou
/// "chave":numero/booleano). Não é um parser de verdade — serve só para os
/// payloads pequenos e fixos deste contrato. Campo ausente -> String vazia.
String jsonCampo(const String &json, const String &chave);
