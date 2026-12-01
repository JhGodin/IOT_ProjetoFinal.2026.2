#pragma once

#include <Arduino.h>

// ---------------------------------------------------------------------------
// Totem de SAÍDA: lê a pulseira, mostra o QR de pagamento, despede.
//
//   AguardandoRFID --(chip lido, deve algo)-----> MostrandoPix
//   AguardandoRFID --(chip lido, não deve nada)--> Despedida
//   MostrandoPix   --(pagamento ok)--------------> Despedida
//   MostrandoPix   --(botão | 120 s sem pagar)---> AguardandoRFID
//   Despedida      --(botão | 30 s)--------------> AguardandoRFID
// ---------------------------------------------------------------------------

enum class SaidaEstado : uint8_t {
  AguardandoRFID,
  MostrandoPix,
  Despedida,
};

void totemSaidaBegin();
void totemSaidaLoop();
