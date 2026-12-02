#pragma once

#include <Arduino.h>

// ===========================================================================
//  CONTRATO COM O RESTO DA EQUIPE
// ---------------------------------------------------------------------------
//  Nada aqui é implementado pela parte de desenho/ordenação. Este arquivo é a
//  lista do que os colegas precisam entregar, escrita como código para que os
//  totens já compilem e possam ser revisados antes da integração.
// ===========================================================================

// --- Dados que o chip RFID carrega -----------------------------------------
// Uma leitura bem-sucedida devolve isto preenchido. É tudo o que a pulseira
// guarda, então o totem nunca precisa consultar o servidor para identificar
// alguém.
struct User {
  String uid;             // UID do chip
  String name;
  String cpfCnpj;
  float  divida = 0;      // devolvido por lerUsuario(), via totem/usuario/resposta
  uint32_t ultimoConsumoId = 0; // limite dos consumos incluidos nessa divida
};

// --- Show, empurrado pelo servidor IoT para os totens de palco -------------
struct Show {
  String artista;
  String palco;
  String horario;         // "22:30"
};

// --- RFID ----------------------------------------------

/// Lê o UID do leitor físico ou do tópico MQTT rfid, sem consultar o servidor.
/// O leitor físico tem prioridade e descarta o UID MQTT pendente.
/// false = nenhuma leitura disponível neste instante (caso normal, não é erro).
/// Não bloqueia. Usado pela entrada, que só precisa do UID para anunciar a
/// chegada — nome/dívida não importam ali.
bool lerTag(String &uid);

/// Lê o UID pelo leitor físico ou MQTT e busca nome/dívida no servidor.
/// false = nenhuma leitura, ou servidor não respondeu a tempo (mesmo
/// tratamento: o totem só continua esperando).
/// Não bloqueia por mais que um timeout curto: os totens chamam isso a cada
/// volta do loop.
bool lerUsuario(User &user);

/// Anuncia a chegada de uma pulseira ao servidor (publica o UID), para a
/// entrada. Quem faz o cadastro de verdade é o site, no celular da pessoa —
/// o totem só avisa "essa pulseira acabou de passar aqui".
/// false = não deu para publicar agora (sem rede); o totem tenta de novo.
///
/// EQUIPE: isto substitui o fluxo antigo de ingresso em QR + gravação de
/// pulseira em branco (validarIngresso/gravarRFID). Esse modelo foi
/// abandonado: o cadastro (nome+CPF) já acontece pelo site, e a pulseira só
/// carrega um UID — nada é escrito nela pelo totem.
bool anunciarChegada(const String &uid);

// --- Pagamento na saída --------------------------------
// O pedido do PIX em si é equipeMqttEnviarPedidoPix()/equipeMqttAguardarQrCode()
// (ver equipe_mqtt.h) -- a saída fala direto com o MQTT ali.

/// true quando o webhook confirmou exatamente este ID de pagamento.
bool pagamentoConfirmado(const String &idPagamento);

// --- Cardápio / AP WiFi ------------------------------

/// EQUIPE: o pedido inteiro acontece no celular, contra o AP/servidor — o
/// totem não participa dele. O fechamento do pedido (cozinha + débito na
/// conta) é server/banco, e o totem já está livre para a próxima pessoa
/// nesse momento.
///
/// Lê o UID pelo leitor físico ou MQTT e busca nome+link do cardápio
/// numa única ida-e-volta MQTT
/// (totem/cardapio/pedido -> resposta). Usado só pelo totem de comida, que
/// não precisa de dívida.
/// false = nenhuma leitura disponível, ou servidor não respondeu/não achou o uid —
/// mesmo tratamento de "normal, tenta de novo" dos outros.
bool buscarComida(String &nome, String &link);
