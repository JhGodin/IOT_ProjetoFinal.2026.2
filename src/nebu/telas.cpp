#include "telas.h"

#include "display.h"

// Fontes usadas (todas existem no U8g2_for_Adafruit_GFX; o sufixo _te cobre
// os acentos — trocar para _tr comeria "ã", "á", "é" silenciosamente).
#define FONTE_GRANDE  u8g2_font_helvB18_te
#define FONTE_MEDIA   u8g2_font_helvB14_te
#define FONTE_PEQUENA u8g2_font_helvB10_te
#define FONTE_SETA    u8g2_font_open_iconic_arrow_2x_t

// Layout do painel em paisagem: 296 x 128.
// Telas com QR usam a metade esquerda para o código e a direita para o texto.
static const int16_t QR_X    = 8;
static const int16_t QR_Y    = 34;
static const int16_t QR_LADO = 86;      // cabe em 128 - 34 - folga
static const int16_t COL_DIR = 108;     // onde começa a coluna de texto

// ---------------------------------------------------------------------------
// Configuração
// ---------------------------------------------------------------------------

void telaBootConfiguracao(const String &ssid) {
  telaComeca();

  textoCentrado(FONTE_MEDIA, 24, "Configurar este totem");

  // Rede aberta, formato padrão de QR de wifi: o celular já entra sem
  // precisar digitar nada.
  qrAjustado("WIFI:T:nopass;S:" + ssid + ";;", QR_X, QR_Y, QR_LADO);

  textoCentradoEntre(FONTE_PEQUENA, COL_DIR, telaLargura(), 60, "Escaneie, entre");
  textoCentradoEntre(FONTE_PEQUENA, COL_DIR, telaLargura(), 78, "na rede e abra");
  textoCentradoEntre(FONTE_PEQUENA, COL_DIR, telaLargura(), 100, "192.168.4.1");

  telaTermina(true);
}

/// Desenhada no lugar de uma tela de QR quando o QR não cabe/não dá pra gerar.
static void telaErro(const String &oque) {
  textoCentrado(FONTE_MEDIA, 60, "Erro no " + oque);
  textoCentrado(FONTE_PEQUENA, 84, "Procure a organização");
  telaTermina(true);
}

// ---------------------------------------------------------------------------
// Entrada
// ---------------------------------------------------------------------------

void telaEntradaIngresso(const String &linkCadastro) {
  telaComeca();

  textoCentrado(FONTE_MEDIA, 24, "Escaneie para se cadastrar!");

  qrAjustado(linkCadastro, QR_X, QR_Y, QR_LADO);

  textoCentradoEntre(FONTE_PEQUENA, COL_DIR, telaLargura(), 70,
                     "Depois de preencher,");
  textoCentradoEntre(FONTE_PEQUENA, COL_DIR, telaLargura(), 90,
                     "passe sua pulseira aqui");

  // Seta apontando do texto para o QR.
  texto(FONTE_SETA, QR_X + QR_LADO + 4, 84, "A");

  telaTermina(true);
}

void telaEntradaAguardando() {
  telaComeca();
  textoCentrado(FONTE_GRANDE, 58, "Aguarde");
  textoCentrado(FONTE_MEDIA, 92, "confirmação no celular");
  telaTermina(true);
}

// ---------------------------------------------------------------------------
// Saída
// ---------------------------------------------------------------------------

void telaSaidaPassaRFID() {
  telaComeca();
  textoCentrado(FONTE_GRANDE, 74, "Passe seu RFID");
  telaTermina(true);
}

void telaSaidaPix(const String &conteudoQR) {
  telaComeca();

  // QR quadrado, do tamanho da altura do painel menos a margem.
  const int16_t lado = telaAltura() - 2 * 6;
  if (!qrAjustado(conteudoQR, 6, 6, lado)) {
    telaErro("pagamento");
    return;
  }

  const int16_t colTexto = 6 + lado + 10;
  textoCentradoEntre(FONTE_MEDIA, colTexto, telaLargura(), 58, "Pague com PIX");
  textoCentradoEntre(FONTE_PEQUENA, colTexto, telaLargura(), 82, "Escaneie para");
  textoCentradoEntre(FONTE_PEQUENA, colTexto, telaLargura(), 100, "finalizar");

  telaTermina(true);
}

void telaSaidaAdeus(const String &nome) {
  telaComeca();
  textoCentrado(FONTE_MEDIA, 42, "Pagamento confirmado!");
  // Duas linhas: nome comprido não estoura a largura.
  textoCentrado(FONTE_PEQUENA, 72, "Obrigado,");
  textoCentrado(FONTE_GRANDE, 104, nome + " :)");
  telaTermina(true);
}

// ---------------------------------------------------------------------------
// Comida
// ---------------------------------------------------------------------------

void telaComidaPassaRFID() {
  telaComeca();
  textoCentrado(FONTE_MEDIA, 50, "Passe seu RFID");
  textoCentrado(FONTE_MEDIA, 80, "pra ver o cardápio");
  telaTermina(true);
}

void telaComidaCardapio(const String &linkCardapio, const String &nome) {
  telaComeca();

  // QR da altura do painel menos a margem, igual telaSaidaPix -- não a caixa
  // de QR_LADO das outras telas. O link do cardápio dá um QR de 29 módulos, e
  // qrAjustado() conta 3 módulos de borda de cada lado *multiplicados pela
  // escala*: 3 * (29 + 6) = 105 px. Em QR_LADO (86) ele cai para escala 2, ou
  // seja 2 px por módulo, denso demais para a câmera de um celular pegar.
  //
  // MARGEM é 4 e não 6 de propósito: um IP mais comprido no link (um
  // 192.168.100.123 em vez do 10.0.0.5) passa dos 53 bytes da versão 3 e vai
  // para a 4, 33 módulos. Aí a escala 3 pede 3 * (33 + 6) = 117 px, que cabe
  // em 120 (margem 4) e não cabe em 116 (margem 6).
  const int16_t MARGEM = 4;
  const int16_t lado   = telaAltura() - 2 * MARGEM;

  // O link já vem com o ID do usuário dentro, então este QR é só dele: o
  // pedido feito no celular sai no nome certo sem ninguém digitar login.
  if (!qrAjustado(linkCardapio, MARGEM, MARGEM, lado)) {
    telaErro("cardápio");
    return;
  }

  const int16_t colTexto = MARGEM + lado + 10;

  // Só o primeiro nome: a coluna de texto que sobra ao lado do QR tem 162 px
  // e um nome completo em FONTE_MEDIA passa do fim do painel.
  const int    espaco   = nome.indexOf(' ');
  const String primeiro = espaco > 0 ? nome.substring(0, espaco) : nome;

  textoCentradoEntre(FONTE_MEDIA, colTexto, telaLargura(), 58,
                     primeiro.length() ? ("Oi, " + primeiro + "!") : "Cardápio");
  textoCentradoEntre(FONTE_PEQUENA, colTexto, telaLargura(), 82,
                     "Escaneie e peça");
  textoCentradoEntre(FONTE_PEQUENA, colTexto, telaLargura(), 100,
                     "pelo celular");

  telaTermina(true);
}

// ---------------------------------------------------------------------------
// Palco
// ---------------------------------------------------------------------------

void telaPalco(const Show &show) {
  telaComeca();

  textoCentrado(FONTE_PEQUENA, 22, show.palco);
  tela.drawFastHLine(20, 30, telaLargura() - 40, GxEPD_BLACK);

  textoCentrado(FONTE_GRANDE, 74, show.artista);
  textoCentrado(FONTE_MEDIA, 110, show.horario);

  telaTermina(true);
}

// ---------------------------------------------------------------------------
// Aviso
// ---------------------------------------------------------------------------

void telaAviso(const String &titulo, const String &corpo) {
  // Invertido (fundo preto) para destacar de qualquer tela normal do totem.
  tela.setFullWindow();
  tela.fillScreen(GxEPD_BLACK);
  fontes.setForegroundColor(GxEPD_WHITE);

  textoCentrado(FONTE_GRANDE, 56, titulo);
  textoCentrado(FONTE_MEDIA, 92, corpo);

  fontes.setForegroundColor(GxEPD_BLACK);   // restaura para as telas normais
  telaTermina(true);
}
