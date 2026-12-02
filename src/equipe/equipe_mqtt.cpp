#include "equipe_mqtt.h"

#include <ArduinoJson.h>
#include <MQTT.h>
#include <WiFi.h>

#include "../credenciais/credenciais.h"

// Sem TLS: o broker e o servidor (sites.py) também conversam em texto puro
// na porta 1883. certificados.h existe mas não é usado por ninguém hoje.
static WiFiClient rede;
// O webhook do Asaas e bem maior que as mensagens normais do projeto. O
// exemplo real fica acima de 1 KB, portanto o buffer antigo truncava o JSON.
static MQTTClient mqtt(4096);
static char topicoPaymentQrCode[40] = "";
static String idPagamentoAguardado;
static bool pagamentoRecebido = false;
static String rfidMqttPendente;
static bool novoRfidMqtt = false;
static bool aceitarRfidMqtt = false;
static String avisoPendente;
static bool novoAviso = false;

// Papel escolhido pela tela de configuração, não mais por TOTEM_PAPEL: dois
// totens com o mesmo firmware podem acabar com papéis diferentes.
static char clienteId[24] = "totem-indefinido";
// Vazio até o papel ser escolhido: antes disso não há o que assinar.
static char topicoAviso[32] = "";

void equipeMqttDefinirPapel(const char *papel)
{
  snprintf(clienteId, sizeof(clienteId), "totem-%s", papel);
  snprintf(topicoAviso, sizeof(topicoAviso), FORMATO_TOPICO_AVISO, papel);
}

// Um slot por tópico de resposta assinado — são poucos e fixos, não precisa
// de um mapa de verdade.
struct SlotResposta
{
  const char *topico;
  String payload;
  bool novo = false;
};

static SlotResposta slots[] = {
    {TOPICO_USUARIO_RESPOSTA, "", false},
    {TOPICO_CARDAPIO_RESPOSTA, "", false},
    {TOPICO_PAYMENT_ID, "", false},
    {topicoPaymentQrCode, "", false},
};
static const size_t N_SLOTS = sizeof(slots) / sizeof(slots[0]);

/// Última resposta ainda não consumida para esse tópico. true só uma vez por
/// mensagem nova; chamadas seguintes devolvem false até a próxima chegar.
/// So usada aqui dentro, por isso nao esta no equipe_mqtt.h.
static bool equipeMqttResposta(const char *topicoResposta, String &jsonRecebido);

static void aoChegarMensagem(String topico, String payload)
{
  if (topico == TOPICO_RFID_ENTRADA)
  {
    if (!aceitarRfidMqtt) return;
    payload.trim();
    if (payload.length() == 0) return;
    payload.toUpperCase();
    rfidMqttPendente = payload;
    novoRfidMqtt = true;
    return;
  }

  if (topicoAviso[0] != '\0' && topico == topicoAviso)
  {
    // Ao contrário do rfid, payload vazio NÃO é descartado: vazio é o próprio
    // cancelamento do aviso (sites_nebu.py publica "" pra limpar o tópico).
    avisoPendente = payload;
    novoAviso = true;
    return;
  }

  if (topico == TOPICO_PAGAMENTO_RECEBIDO)
  {
    JsonDocument doc;
    DeserializationError erro = deserializeJson(doc, payload);
    if (erro)
    {
      Serial.println("paymentReceived: JSON invalido: " + String(erro.c_str()));
      return;
    }

    const String evento = doc["event"] | "";
    const String status = doc["payment"]["status"] | "";
    const String idRecebido = doc["payment"]["id"] | "";

    if (evento == "PAYMENT_RECEIVED" && status == "RECEIVED" &&
        idPagamentoAguardado.length() > 0 &&
        idRecebido == idPagamentoAguardado)
    {
      pagamentoRecebido = true;
      Serial.println("Pagamento recebido: " + idRecebido);
    }
    return;
  }

  for (size_t i = 0; i < N_SLOTS; i++)
  {
    if (topico == slots[i].topico)
    {
      slots[i].payload = payload;
      slots[i].novo = true;
      return;
    }
  }
}

void equipeMqttBegin()
{
  WiFi.begin(WIFI_NOME, WIFI_SENHA);
  mqtt.begin("mqtt.janks.dev.br", 1883, rede);
  mqtt.onMessage(aoChegarMensagem);
}

void equipeMqttLoop()
{
  // So pra depuracao em campo: avisa uma vez quando cada camada conecta, pra
  // diferenciar "nao pegou wifi" de "pegou wifi mas nao conectou no broker".
  static bool avisouWifi = false;
  static bool avisouMqtt = false;

  if (WiFi.status() != WL_CONNECTED)
    return;
  if (!avisouWifi)
  {
    Serial.println("WiFi conectado, IP " + WiFi.localIP().toString());
    avisouWifi = true;
  }

  if (!mqtt.connected())
  {
    // DEPURACAO: bracketing connect() -- se travar por minutos, so um destes
    // dois prints vai aparecer (o de antes, nao o de depois), apontando pra
    // dentro da chamada (provavelmente resolucao de DNS de mqtt.janks.dev.br,
    // que nao tem timeout curto garantido).
    Serial.println("MQTT: chamando connect()...");
    bool conectou = mqtt.connect(clienteId, MQTT_USUARIO, MQTT_SENHA);
    Serial.println("MQTT: connect() retornou " + String(conectou));
    if (conectou)
    {
      for (size_t i = 0; i < N_SLOTS; i++)
      {
        if (slots[i].topico[0] == '\0') continue;
        if (!mqtt.subscribe(slots[i].topico))
          Serial.println("MQTT: subscribe() falhou em " + String(slots[i].topico));
      }
      mqtt.subscribe(TOPICO_PAGAMENTO_RECEBIDO);
      // RFID e um evento, nunca um estado: remova qualquer valor retido
      // antes de assinar para nao reler uma tag antiga apos conectar.
      if (!mqtt.publish(TOPICO_RFID_ENTRADA, "", true, 0))
        Serial.println("MQTT: falha ao limpar RFID retido");
      else if (!mqtt.subscribe(TOPICO_RFID_ENTRADA))
        Serial.println("MQTT: subscribe() falhou em " TOPICO_RFID_ENTRADA);
      // O aviso é publicado retido, então um totem que conecta (ou reconecta)
      // depois dele já recebe o que está valendo na assinatura, sem o
      // organizador ter que publicar de novo.
      if (topicoAviso[0] != '\0' && !mqtt.subscribe(topicoAviso))
        Serial.println("MQTT: subscribe() falhou em " + String(topicoAviso));
    }
    else
    {
      Serial.println("MQTT: connect() falhou, erro " + String(mqtt.lastError()));
    }
    return;
  }

  if (!avisouMqtt)
  {
    Serial.println("MQTT conectado em mqtt.janks.dev.br");
    avisouMqtt = true;
  }

  mqtt.loop();
}

bool equipeMqttEnviarPedidoPix(const String &value, const String &cpfCnpj,
                               const String &nome, int idTotem)
{
  snprintf(topicoPaymentQrCode, sizeof(topicoPaymentQrCode),
           "paymentQrCode/%d", idTotem);
  idPagamentoAguardado = "";
  pagamentoRecebido = false;

  if (!equipeMqttPronto())
    return false;

  // Limpa os DOIS slots desta cobranca, nao so o do QR: um paymentID que
  // chegou depois do timeout da pessoa anterior continuaria marcado como
  // "novo" e seria lido como se fosse desta cobranca -- a pessoa pagaria o
  // QR certo e o totem ficaria esperando a confirmacao de um id alheio.
  for (size_t i = 0; i < N_SLOTS; i++)
  {
    if (strcmp(slots[i].topico, topicoPaymentQrCode) == 0 ||
        strcmp(slots[i].topico, TOPICO_PAYMENT_ID) == 0)
    {
      slots[i].payload = "";
      slots[i].novo = false;
    }
  }

  if (!mqtt.subscribe(topicoPaymentQrCode))
    return false;

  JsonDocument doc;
  doc["value"] = value.toFloat();
  doc["dueDate"] = "2027-10-29";
  doc["id_totem"] = idTotem;

  JsonObject customer = doc["customer"].to<JsonObject>();
  customer["name"] = nome;
  customer["cpfCnpj"] = cpfCnpj;

  String json;
  serializeJson(doc, json);

  return equipeMqttPublicar(TOPICO_PIX_PEDIDO, json);
}

bool equipeMqttAguardarQrCode(int idTotem, uint32_t timeoutMs, String &qrCode,
                             String &idPagamento)
{
  char topicoEsperado[40];
  snprintf(topicoEsperado, sizeof(topicoEsperado),
           "paymentQrCode/%d", idTotem);

  if (strcmp(topicoPaymentQrCode, topicoEsperado) != 0)
  {
    snprintf(topicoPaymentQrCode, sizeof(topicoPaymentQrCode),
             "%s", topicoEsperado);
  }

  if (!equipeMqttPronto())
    return false;

  if (!mqtt.subscribe(topicoPaymentQrCode))
    return false;
  if (!mqtt.subscribe(TOPICO_PAYMENT_ID))
    return false;

  qrCode = "";
  idPagamento = "";

  const uint32_t comeco = millis();
  while (millis() - comeco < timeoutMs)
  {
    equipeMqttLoop();

    // Duas mensagens cruas (nao-JSON) publicadas juntas, em topicos
    // separados: o "copia e cola" do PIX e o ID da cobranca. Nenhuma tem
    // "uid" pra casar uma com a outra -- so dá pra esperar as duas chegarem
    // dentro do mesmo timeout.
    if (qrCode.length() == 0) equipeMqttResposta(topicoPaymentQrCode, qrCode);
    if (idPagamento.length() == 0) equipeMqttResposta(TOPICO_PAYMENT_ID, idPagamento);

    if (qrCode.length() > 0 && idPagamento.length() > 0)
    {
      idPagamentoAguardado = idPagamento;
      pagamentoRecebido = false;
      Serial.println("Aguardando pagamento: " + idPagamentoAguardado);
      return true;
    }

    delay(50);
  }

  Serial.println("paymentQrCode: faltou " +
                  String(qrCode.length() == 0 ? "o QR" : "o paymentID") +
                  " dentro do timeout");
  return false;
}

bool equipeMqttPagamentoConfirmado(const String &idPagamento)
{
  if (idPagamento.length() == 0 || idPagamento != idPagamentoAguardado ||
      !pagamentoRecebido)
    return false;

  pagamentoRecebido = false;
  idPagamentoAguardado = "";
  return true;
}

bool equipeMqttPronto()
{
  return WiFi.status() == WL_CONNECTED && mqtt.connected();
}

bool equipeMqttLerRfid(String &uid)
{
  if (!novoRfidMqtt) return false;
  uid = rfidMqttPendente;
  equipeMqttDescartarRfid();
  return true;
}

void equipeMqttDescartarRfid()
{
  rfidMqttPendente = "";
  novoRfidMqtt = false;
}

void equipeMqttAceitarRfid(bool aceitar)
{
  aceitarRfidMqtt = aceitar;
  if (!aceitar) equipeMqttDescartarRfid();
}

bool equipeMqttLerAviso(String &payload)
{
  if (!novoAviso) return false;
  payload = avisoPendente;
  avisoPendente = "";
  novoAviso = false;
  return true;
}

bool equipeMqttPublicar(const char *topico, const String &payload)
{
  if (!equipeMqttPronto())
    return false;
  return mqtt.publish(topico, payload);
}

bool equipeMqttPedir(const char *topicoPedido, const String &uid)
{
  return equipeMqttPublicar(topicoPedido, "{\"uid\":\"" + uid + "\"}");
}

bool equipeMqttAvisarDividaPaga(const String &uid, const String &idPagamento,
                               uint32_t ultimoConsumoId)
{
  JsonDocument doc;
  doc["uid"] = uid;
  doc["payment_id"] = idPagamento;
  doc["ultimoConsumoId"] = ultimoConsumoId;
  String payload;
  serializeJson(doc, payload);
  return equipeMqttPublicar(TOPICO_DIVIDA_PAGA, payload);
}

static bool equipeMqttResposta(const char *topicoResposta, String &jsonRecebido)
{
  for (size_t i = 0; i < N_SLOTS; i++)
  {
    if (strcmp(topicoResposta, slots[i].topico) != 0)
      continue;
    if (!slots[i].novo)
      return false;
    jsonRecebido = slots[i].payload;
    slots[i].novo = false;
    return true;
  }
  return false;
}

bool equipeMqttAguardar(const char *topicoResposta, const String &uid,
                        uint32_t timeoutMs, String &jsonRecebido)
{
  const uint32_t comeco = millis();
  while (millis() - comeco < timeoutMs)
  {
    equipeMqttLoop();

    String json;
    if (equipeMqttResposta(topicoResposta, json) && jsonCampo(json, "uid") == uid)
    {
      jsonRecebido = json;
      return true;
    }

    delay(50);
  }
  return false;
}

String jsonCampo(const String &json, const String &chave)
{
  JsonDocument doc;
  if (deserializeJson(doc, json))
    return "";              // não é JSON: mesmo "" de campo ausente
  JsonVariantConst valor = doc[chave];
  return valor.isNull() ? "" : valor.as<String>();
}
