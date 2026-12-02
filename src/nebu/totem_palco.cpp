#include "totem_palco.h"

#include "aviso.h"

// Nada publica a programação pra este totem ainda: totem/palco/shows não tem
// produtor (sites.py) nem consumidor (equipe_mqtt.cpp). Enquanto isso o palco
// só cede a tela pros avisos do organizador.
//
// Pra voltar a mostrar shows: assinar totem/palco/shows, montar um Show com
// ArduinoJson e chamar telaPalco() (ver telas.h) -- é o único pedaço que falta.

void totemPalcoBegin() {}

void totemPalcoLoop() {
  avisoTrata();
  // Sem shows, o palco não tem tela própria pra onde voltar quando o aviso é
  // cancelado: o último aviso fica no painel até chegar outro. Consome o
  // one-shot de propósito, pra isso ser decisão e não flag esquecida.
  avisoAcabou();
}
