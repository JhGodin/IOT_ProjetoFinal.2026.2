# IOT_ProjetoFinal.2026.2

Projeto Final de Internet das Coisas.

Projeto de totem informativo e pagamento

## Entrada de RFID no firmware do totem

Os totens de entrada, saída e comida aceitam o UID pelo leitor físico ou por
uma mensagem MQTT no tópico `rfid`, no mesmo broker já usado pelo projeto.
Publique o UID como texto, por exemplo `E0 E0 95 13`, sem `retain`. Cada
mensagem MQTT é consumida uma vez; se o leitor físico detectar uma tag na
mesma tentativa de leitura, o UID físico tem prioridade e o MQTT pendente é
descartado.

O `ESP_login.cpp` publica o UID em `rfid` para os totens e em `totem/rfid`
para o servidor. O totem só aceita mensagens de `rfid` enquanto aguarda uma
leitura; mensagens recebidas durante outro atendimento são descartadas. Ao
conectar, ele limpa um eventual valor retido nesse tópico de eventos.

O tópico `totem/rfid` continua sendo a publicação do totem para o servidor.
Todos os totens assinantes de `rfid` recebem a mesma mensagem.

## Compilar e gravar no VSCode (Windows)

Passo a passo num PC novo. O `platformio.ini` é versionado: sem ele o PlatformIO
não reconhece a pasta como projeto, então **não apague nem substitua** o da raiz.
Ele segue o formato do `Projeto08` da disciplina (a mesma platform do pioarduino,
a mesma `base_para_projeto` herdada com `extends`, as mesmas opções de gravação),
só com um env por sketch nosso e as versões das bibliotecas travadas.

1. Instalar a extensão **PlatformIO IDE** no VSCode. Ela traz o Python e o
   toolchain dela; a extensão C/C++ da Microsoft não é necessária.
2. Clonar o repositório e abrir a pasta clonada pelo próprio VSCode
   (`File > Open Folder`) — o `platformio.ini` precisa estar na raiz da pasta
   aberta. Vale clonar num caminho curto (`C:\iot`, por exemplo): caminho longo
   demais estoura o limite de 260 caracteres do Windows no meio da compilação.
3. Criar as credenciais (o arquivo real nunca vai pro Git):

   ```
   copy exemplos\credenciais.exemplo.h src\credenciais\credenciais.h
   ```

   e preencher WiFi + MQTT. Sem esse arquivo o firmware não compila.
4. Compilar: `Ctrl+Alt+B`, ou o ✓ na barra de baixo. A **primeira** compilação
   baixa ~1 GB de toolchain e bibliotecas, então precisa de internet e demora;
   as seguintes são rápidas e offline.
5. Ligar a placa na porta **USB nativa** do ESP32-S3 (a que fica do lado do
   LED, não a do CP2102, se a sua placa tiver as duas). O Windows 10/11 a
   reconhece como `USB Serial Device (COMx)` sem driver extra. Se nenhuma porta
   aparecer: segurar o botão BOOT, plugar o cabo, soltar o BOOT.
6. Gravar: a seta `→` na barra de baixo. A porta é detectada sozinha — não
   existe `upload_port` fixo no `platformio.ini` de propósito, justamente pra
   funcionar em COM3 no Windows e em `/dev/ttyACM0` no Linux sem editar nada.
7. Mandar o `data/boot_esp.html` pro LittleFS da placa: na barra lateral do
   PlatformIO, `Platform > Upload Filesystem Image`. Sem isso a tela de escolha
   do papel não abre no celular (o totem responde "boot_esp.html nao
   encontrado").
8. Ver o Serial: o ícone de tomada na barra de baixo, 115200.

Três envs, todos selecionáveis no seletor de env da barra de baixo:

| env | o que é |
| --- | --- |
| `esp32-s3-devkitc-1` | o firmware do totem (é o padrão) |
| `teste_rfid` | teste isolado do MFRC522: pisca o LED ao ler uma tag |
| `login` | firmware antigo de login (`ESP_login.cpp`), fora do totem |

Dois tropeços comuns no Windows:

- **`Could not open COMx`** na gravação: o monitor serial está com a porta
  aberta. Fechar o monitor (o 🗑 no painel) e gravar de novo.
- **A placa grava mas o monitor fica vazio**: faltou
  `-DARDUINO_USB_CDC_ON_BOOT=1` no `build_flags` do env. Os três já têm — se
  criarem um env novo, ele precisa dessa flag também.

## Arquivos

- `src/sites.cpp`: versao destinada ao ESP32.
- `src/sites_teste.cpp`: adaptacao para testes locais no Windows.
- `src/certificados.h`: certificados publicos usados na configuracao TLS.
- `src/credenciais.exemplo.h`: modelo de configuracao do laboratório.
- `data/login.html`: formulario para o cadastro.
- `pdf/Resumo08.pdf`: material de referencia da aula.

## Configuracao local

Copie `src/credenciais.exemplo.h` para `src/credenciais.h` e preencha os dados
de Wi-Fi e MQTT. O arquivo real de credenciais e `credenciais.txt` sao locais
e nao devem ser versionados.

## Estado atual

A versao ESP32 depende de configurar a placa, as bibliotecas e a porta TLS
do broker (`portaTLS`, ainda pendente no codigo). O formulario envia os dados
por POST e o programa monta um JSON para publicar em `totem/login`.
A gravacao local do JSON ainda nao foi implementada.

A adaptacao Windows ainda usa `/cadastro`, leitura de `data/ajustes.html` e
somente GET. Ela precisa ser sincronizada com o formulario atual, renomeado
para `data/login.html`, e com as novas rotas, POST e MQTT da versao ESP32.

## Compilacao do teste Windows

Com MinGW-w64 instalado, execute na raiz do projeto:

```powershell
g++ -std=c++17 src/sites_teste.cpp -o sites_teste.exe -lws2_32
.\sites_teste.exe
```

Os executaveis sao gerados localmente e nao sao enviados ao GitHub.

## Arquivos HTML na placa

Com o ambiente da placa configurado no PlatformIO, use as tarefas
`Build Filesystem Image` e `Upload Filesystem Image` para enviar a pasta `data`
ao LittleFS. O arquivo e acessado na placa como `/login.html`.
Ao configurar a compilacao do ESP32, exclua `src/sites_teste.cpp`, que e
especifico do Windows.

## Produtos, cardápio e registro de consumo (Gabriel, semanas 1 e 2)

> Observação: as seções acima ("Arquivos", "Configuracao local", "Estado atual",
> "Compilacao do teste Windows") descrevem a versão antiga do servidor em C++.
> O servidor atual é o `src/sites.py` (Flask), descrito abaixo.

### Banco de dados

O servidor usa três tabelas do PostgreSQL do grupo, criadas no Beekeeper Studio.
O `banco/tabelas.sql` não cria tabelas: documenta as colunas esperadas e traz as consultas usadas.

- `clientes`: id, nome, cpf, rfid, link, email, celular.
- `produtos`: id, nome, preco (em centavos, como no Projeto 04: 2500 = R$ 25,00).
- `consumos`: uma linha por produto pedido - cpf, codigo_produto, quantidade e preco no
  momento da compra (id e data_hora automáticos), mais `pagou` (booleano) e
  `payment_id` (identificador da cobrança que quitou o registro).
  O servidor cria essas colunas ao iniciar, com `FALSE` para novos consumos;
  após a confirmação do PIX, marca como `TRUE` os consumos daquela cobrança.
  A dívida e o total mostrado na loja somam somente `pagou = FALSE`.
- `payment`: o fluxo Node-RED grava `payment_id`, `cpf` e `status`. A quitação
  confere o ID, o CPF e o estado `RECEIVED` nessa tabela. O servidor também
  assina `paymentReceived`: quando a soma pendente coincide exatamente com o
  valor recebido, quita os consumos sem depender do aviso do totem.

Consumos antigos recebem `pagou = FALSE` na migração. Se já houve pagamentos
antes dessa mudança, confira os recibos e marque os consumos correspondentes
como pagos no banco; o CPF sozinho não permite identificar com segurança quais
compras foram quitadas quando há várias visitas.
Depois de conferir os IDs dos consumos quitados, use por exemplo
`UPDATE consumos SET pagou = TRUE WHERE id IN (1, 2);`, substituindo os IDs
pelos registros efetivamente pagos.

Ao ligar, o servidor confere essas tabelas e mostra no terminal `Tabela ...: ok` ou o erro.

### Rotas do `src/sites.py`

Produtos (semana 1), só para o organizador:

- `GET /produtos`: pede o login do organizador (o mesmo usuário e senha de `/avisos`,
  `ADMIN_USUARIO` e `ADMIN_SENHA` do `credenciais.py`) e lista os produtos com código e preço.
- `POST /produtos`: cadastra um produto (nome e preço em reais, como `25,90`, guardado em
  centavos) ou remove um existente. Não é preciso fazer INSERT no banco.

Consumo (semana 2):

- `GET /loja?id=...`: confere o `id` do link do cliente (coluna `link`), busca os produtos
  no banco e mostra `templates/loja.html` com nome e preço.
- `POST /loja?id=...`: lê as quantidades (`item1`, `item2`, ... = código do produto), valida
  (quantidade não numérica/negativa ou pedido vazio), grava em `consumos` e mostra
  `templates/pedido_confirmado.html` com o total do pedido e o total já consumido pelo cliente.
- Erros do pedido aparecem em `templates/pedido_invalido.html`.

O link gerado no cadastro usa o endereço em que o servidor foi aberto (por exemplo
`http://localhost:5000/loja?id=...`), não mais o IP fixo do ESP. Para clientes cadastrados
antes dessa mudança, o `banco/tabelas.sql` tem um `UPDATE` que corrige os links antigos.

### Estilo único (`src/static/estilo.css`)

O CSS que se repetia em cada página (cards, botões, formulário, controles de
quantidade, tabela) fica em `src/static/estilo.css`. Cada página do Flask importa com:

```html
<link rel="stylesheet" href="{{ url_for('static', filename='estilo.css') }}">
```

O Flask serve a pasta `static` sozinho. Já usam: `loja.html`, `pedido_confirmado.html`,
`pedido_invalido.html` e `produtos.html`. As demais páginas podem trocar o `<style>` por essa linha.
O `templates/cardapio.html` original continua igual (é o usado pelo `ESP_cardapio.cpp`);
o `loja.html` é a mesma página, mas com os itens vindos do banco.

### Como testar

1. Copiar `exemplos/credenciais.exemplo.py` para `src/credenciais/credenciais.py` e preencher
   (banco, MQTT e `ADMIN_USUARIO`/`ADMIN_SENHA`).
2. Dentro da pasta `src`, rodar `python sites.py`. O terminal deve mostrar `Tabela clientes: ok`,
   `Tabela produtos: ok` e `Tabela consumos: ok`.
3. Abrir `http://localhost:5000/produtos`, entrar como organizador e cadastrar alguns produtos.
4. Fazer um cadastro em `http://localhost:5000/` (nome e CPF válido).
5. No Beekeeper, rodar `SELECT nome, link FROM clientes;` e abrir o link do cliente no navegador.
6. Escolher os itens, confirmar e conferir as linhas novas em `consumos`.
