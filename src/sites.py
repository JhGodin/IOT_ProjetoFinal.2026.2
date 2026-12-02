import json
import socket
import time
from secrets import token_urlsafe
from threading import Thread

import paho.mqtt.client as mqtt_python  # MQTT: apenas recebimento.

from flask import Flask, request, redirect, render_template, session
from sqlalchemy import URL, create_engine, text
from sqlalchemy.exc import IntegrityError, SQLAlchemyError
from credenciais import credenciais
# MQTT: constantes importadas diretamente do arquivo Python de credenciais.
from credenciais.credenciais import MQTT_CLIENTE_ID, MQTT_USUARIO, MQTT_SENHA
# credenciais do organizador, usadas tambem pelo /produtos (ver sites_nebu.py para /avisos)
from credenciais.credenciais import ADMIN_USUARIO, ADMIN_SENHA
from validate_docbr import CPF

from sites_nebu import registrarNebu


def obterIpLocal():
    # Pergunta pro sistema qual IP seria usado pra alcançar a internet, sem
    # mandar nada de verdade (UDP connect() so escolhe a rota, nao transmite).
    # Assim o link do cardapio nao fica preso a um IP hardcoded que muda a
    # cada vez que o laptop troca de rede/pega outro IP por DHCP.
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(("8.8.8.8", 80))
        return s.getsockname()[0]
    except OSError:
        return "127.0.0.1"
    finally:
        s.close()


IP_LOCAL = obterIpLocal()

BD = URL.create(
    drivername=credenciais.BD_TIPO, host=credenciais.BD_HOST, port=credenciais.BD_PORTA,
    database=credenciais.BD_NOME, username=credenciais.BD_USUARIO, password=credenciais.BD_SENHA,
) if credenciais.BD_TIPO else None

engine = create_engine(BD) if BD else None
if engine is None:
    raise RuntimeError("ERRO: Banco de dados não configurado.")
with engine.begin() as conexao:
    conexao.execute(text('ALTER TABLE "clientes" ADD COLUMN IF NOT EXISTS celular TEXT'))
    conexao.execute(text('ALTER TABLE "clientes" ADD COLUMN IF NOT EXISTS email TEXT'))
    # id do totem e so um numero de enfeite (um totem por tipo, de cada vez) --
    # quem identifica de verdade e o tipo, por isso o UNIQUE fica nele, nao no id.
    # "totens" pode nem existir ainda no banco de verdade (nunca foi criada no
    # Beekeeper), diferente de "clientes" -- por isso cria a tabela tambem,
    # nao so o indice.
    conexao.execute(text(
        'CREATE TABLE IF NOT EXISTS "totens" (id SERIAL PRIMARY KEY, tipo TEXT NOT NULL)'
    ))
    conexao.execute(text('CREATE UNIQUE INDEX IF NOT EXISTS idx_totens_tipo ON "totens" (tipo)'))
    conexao.execute(text(
        'ALTER TABLE "consumos" ADD COLUMN IF NOT EXISTS pagou BOOLEAN NOT NULL DEFAULT FALSE'
    ))
    conexao.execute(text(
        'ALTER TABLE "consumos" ADD COLUMN IF NOT EXISTS payment_id TEXT'
    ))



mqtt = mqtt_python.Client(
    callback_api_version=mqtt_python.CallbackAPIVersion.VERSION2,
    client_id=MQTT_CLIENTE_ID,
    reconnect_on_failure=True,
)
mqtt.username_pw_set(MQTT_USUARIO, MQTT_SENHA)


leituraRFID = None
cpfAtual = None




def ConectarMQTT(cliente, dados_usuario, flags, codigo, propriedades):
    if codigo.is_failure:
        print(f"Conexao MQTT recusada: {codigo}", flush=True)
        return

    topicos = ("totem/rfid", "totem/registro", "totem/usuario/pedido",
               "totem/cardapio/pedido", "totem/divida/paga", "paymentReceived")
    for topico in topicos:
        resultado, _ = cliente.subscribe(topico, qos=0)
        if resultado != mqtt_python.MQTT_ERR_SUCCESS:
            print(f"Falha ao assinar {topico}: {resultado}", flush=True)
def tratarRegistroTotem(payload):
    try:
        dados = json.loads(payload)
    except ValueError:
        print(f"totem/registro: payload invalido: {payload!r}", flush=True)
        return

    tipo = dados.get("tipo", "").strip()
    if not tipo:
        return

    # So existe um totem de cada tipo por vez (projeto de aula) -- o "id" que
    # o ESP manda e so de enfeite, quem decide se e repetido e o tipo.
    try:
        with engine.begin() as conexao:
            conexao.execute(
                text('INSERT INTO "totens" (tipo) VALUES (:tipo) ON CONFLICT (tipo) DO NOTHING'),
                {"tipo": tipo},
            )
    except SQLAlchemyError as erro:
        print(f"totem/registro: erro ao gravar '{tipo}': {erro}", flush=True)
def tratarPedidoUsuario(payload):
    # Substitui o Node-RED pra totem/usuario/pedido -> totem/usuario/resposta:
    # o totem so manda o uid, aqui busca nome/divida pelo rfid ja vinculado
    # no cadastro (ver tratarDadosRfid). A conta usa o mesmo filtro de
    # pendentes que calcularDivida(), exibida na loja.
    try:
        dados = json.loads(payload)
    except ValueError:
        print(f"totem/usuario/pedido: payload invalido: {payload!r}", flush=True)
        return

    uid = dados.get("uid", "").strip()
    if not uid:
        return

    try:
        with engine.connect() as conexao:
            usuario = conexao.execute(
                text('SELECT nome, cpf FROM "clientes" WHERE rfid = :rfid'),
                {"rfid": uid},
            ).first()
    except SQLAlchemyError as erro:
        print(f"totem/usuario/pedido: erro ao consultar '{uid}': {erro}", flush=True)
        mqtt.publish("totem/usuario/resposta", json.dumps({"uid": uid, "erro": "banco indisponivel"}))
        return

    if usuario is None:
        mqtt.publish("totem/usuario/resposta", json.dumps({"uid": uid, "erro": "rfid nao cadastrado"}))
        return

    # consumos/produtos guardam preco em centavos (ver formatarReais) -- o
    # totem espera reais, com duas casas (totem_saida.cpp: String(divida, 2)).
    try:
        with engine.connect() as conexao:
            pendentes = conexao.execute(
                text('SELECT COALESCE(SUM(quantidade * preco), 0) AS total, '
                     'COALESCE(MAX(id), 0) AS ultimo_id FROM "consumos" '
                     'WHERE cpf = :cpf AND pagou = FALSE'),
                {"cpf": usuario.cpf},
            ).one()
    except SQLAlchemyError as erro:
        print(f"totem/usuario/pedido: erro ao calcular divida de {usuario.cpf}: {erro}", flush=True)
        mqtt.publish("totem/usuario/resposta", json.dumps({"uid": uid, "erro": "banco indisponivel"}))
        return
    divida = pendentes.total / 100
    resposta = {"uid": uid, "nome": usuario.nome, "cpfCnpj": usuario.cpf,
                "divida": divida, "ultimoConsumoId": pendentes.ultimo_id}
    mqtt.publish("totem/usuario/resposta", json.dumps(resposta))
def tratarPedidoCardapio(payload):
    # totem/cardapio/pedido -> totem/cardapio/resposta: nome+link numa unica
    # consulta (buscarComida(), em equipe.cpp -- substitui o par
    # usuario/pedido + cardapio/pedido encadeados por uma unica ida-e-volta).
    # O link ja foi gerado no cadastro (clientes.link), nao gera um novo.
    try:
        dados = json.loads(payload)
    except ValueError:
        print(f"totem/cardapio/pedido: payload invalido: {payload!r}", flush=True)
        return

    uid = dados.get("uid", "").strip()
    if not uid:
        return

    try:
        with engine.connect() as conexao:
            usuario = conexao.execute(
                text('SELECT nome, link FROM "clientes" WHERE rfid = :rfid'),
                {"rfid": uid},
            ).first()
    except SQLAlchemyError as erro:
        print(f"totem/cardapio/pedido: erro ao consultar '{uid}': {erro}", flush=True)
        mqtt.publish("totem/cardapio/resposta", json.dumps({"uid": uid, "erro": "banco indisponivel"}))
        return

    if usuario is None or not usuario.link:
        mqtt.publish("totem/cardapio/resposta", json.dumps({"uid": uid, "erro": "sem link de cardapio"}))
        return

    resposta = {"uid": uid, "nome": usuario.nome, "link": usuario.link}
    mqtt.publish("totem/cardapio/resposta", json.dumps(resposta))
def tratarDividaPaga(payload):
    # Quita somente os consumos incluidos na cobranca confirmada.
    try:
        dados = json.loads(payload)
    except ValueError:
        print(f"totem/divida/paga: payload invalido: {payload!r}", flush=True)
        return

    uid = dados.get("uid", "").strip()
    payment_id = dados.get("payment_id", "")
    ultimo_id = dados.get("ultimoConsumoId")
    if (not uid or not isinstance(payment_id, str) or not payment_id or
            type(ultimo_id) is not int or ultimo_id <= 0):
        return

    try:
        with engine.begin() as conexao:
            usuario = conexao.execute(
                text('SELECT cpf FROM "clientes" WHERE rfid = :rfid'),
                {"rfid": uid},
            ).first()

            if usuario is None:
                print(f"totem/divida/paga: rfid '{uid}' nao cadastrado", flush=True)
                return

            # O Node-RED atualiza payment por outro ramo do webhook; a mensagem
            # ao totem pode chegar antes do COMMIT desse UPDATE.
            prazo = time.monotonic() + 5
            while True:
                pagamento = conexao.execute(
                    text('SELECT 1 FROM payment WHERE payment_id = :payment_id '
                         'AND cpf = :cpf AND status = :status'),
                    {"payment_id": payment_id, "cpf": usuario.cpf, "status": "RECEIVED"},
                ).first()
                if pagamento is not None or time.monotonic() >= prazo:
                    break
                time.sleep(0.2)
            if pagamento is None:
                print(f"totem/divida/paga: pagamento {payment_id} nao confirmado para {usuario.cpf}", flush=True)
                return

            if conexao.execute(
                text('SELECT 1 FROM "consumos" WHERE payment_id = :payment_id LIMIT 1'),
                {"payment_id": payment_id},
            ).first() is not None:
                return

            quitados = conexao.execute(
                text('UPDATE "consumos" SET pagou = TRUE, payment_id = :payment_id '
                     'WHERE cpf = :cpf AND pagou = FALSE AND id <= :ultimo_id'),
                {"cpf": usuario.cpf, "ultimo_id": ultimo_id, "payment_id": payment_id},
            ).rowcount
    except SQLAlchemyError as erro:
        print(f"totem/divida/paga: erro ao quitar '{uid}': {erro}", flush=True)
        return

    print(f"totem/divida/paga: {quitados} consumo(s) quitados de {usuario.cpf}", flush=True)


def tratarPagamentoRecebido(payload):
    # O webhook chega pelo Node-RED mesmo quando o aviso posterior do totem
    # falha. A tabela payment guarda value em centavos (fluxo Node-RED).
    try:
        dados = json.loads(payload)
        pagamento = dados.get("payment", {})
        if (dados.get("event") != "PAYMENT_RECEIVED" or
                pagamento.get("status") != "RECEIVED"):
            return
        payment_id = pagamento.get("id")
        if not isinstance(payment_id, str) or not payment_id:
            return
    except (ValueError, AttributeError):
        print("paymentReceived: payload invalido", flush=True)
        return

    try:
        with engine.begin() as conexao:
            # O INSERT em payment pode chegar pouco depois da publicacao MQTT.
            prazo = time.monotonic() + 5
            while True:
                cobranca = conexao.execute(
                    text('UPDATE payment SET status = :status '
                         'WHERE payment_id = :payment_id RETURNING cpf, value'),
                    {"status": "RECEIVED", "payment_id": payment_id},
                ).first()
                if cobranca is not None or time.monotonic() >= prazo:
                    break
                time.sleep(0.2)
            if cobranca is None:
                print(f"paymentReceived: {payment_id} ausente em payment", flush=True)
                return
            if conexao.execute(
                text('SELECT 1 FROM "consumos" WHERE payment_id = :payment_id LIMIT 1'),
                {"payment_id": payment_id},
            ).first() is not None:
                return

            pendentes = conexao.execute(
                text('SELECT COALESCE(SUM(quantidade * preco), 0) AS total, '
                     'COALESCE(MAX(id), 0) AS ultimo_id FROM "consumos" '
                     'WHERE cpf = :cpf AND pagou = FALSE'),
                {"cpf": cobranca.cpf},
            ).one()
            if pendentes.total <= 0 or pendentes.total != cobranca.value:
                print(f"paymentReceived: {payment_id} exige conciliacao; "
                      f"cobranca={cobranca.value}, pendente={pendentes.total}", flush=True)
                return

            quitados = conexao.execute(
                text('UPDATE "consumos" SET pagou = TRUE, payment_id = :payment_id '
                     'WHERE cpf = :cpf AND pagou = FALSE AND id <= :ultimo_id'),
                {"payment_id": payment_id, "cpf": cobranca.cpf,
                 "ultimo_id": pendentes.ultimo_id},
            ).rowcount
    except SQLAlchemyError as erro:
        print(f"paymentReceived: erro ao quitar {payment_id}: {erro}", flush=True)
        return
    print(f"paymentReceived: {quitados} consumo(s) quitados", flush=True)

def recebeuMensagem(cliente, dados_usuario, mensagem):
    global leituraRFID
    global cpfAtual

    print(mensagem)

    payload = mensagem.payload.decode("utf-8", errors="replace")
    if mensagem.topic == "totem/registro":
        tratarRegistroTotem(payload)
        return
    if mensagem.topic == "totem/usuario/pedido":
        tratarPedidoUsuario(payload)
        return
    if mensagem.topic == "totem/cardapio/pedido":
        tratarPedidoCardapio(payload)
        return
    if mensagem.topic == "totem/divida/paga":
        tratarDividaPaga(payload)
        return
    if mensagem.topic == "paymentReceived":
        tratarPagamentoRecebido(payload)
        return

    if mensagem.topic != "totem/rfid" or mensagem.retain:
        return

    if cpfAtual != None:

        leituraRFID = mensagem.payload.decode("utf-8", errors="replace").strip() or None
        print(leituraRFID)

mqtt.on_connect = ConectarMQTT
mqtt.on_message = recebeuMensagem
mqtt.reconnect_delay_set(min_delay=1, max_delay=1)
mqtt.connect_async("mqtt.janks.dev.br", 1883, 10)

threadMQTT = Thread(target=mqtt.loop_forever,
                    kwargs={"retry_first_connection": True}, daemon=True)
threadMQTT.start()


app = Flask(__name__)
app.secret_key = token_urlsafe(32)

registrarNebu(app, mqtt, engine)


@app.route("/", methods=["POST"])
def tratarDados():
    global cpfAtual

    telefoneUsuario = request.form.get("telefone", "").strip()
    emailUsuario = request.form.get("email", "").strip()
    if not telefoneUsuario or not emailUsuario:
        return "Informe o telefone e o email.", 400

    cpfUsuario = request.form.get("cpf", "")
    if not CPF().validate(cpfUsuario):
        return render_template("cpf_invalido.html"), 400

    consulta = text('SELECT cpf FROM "clientes" WHERE cpf = :cpf')

    try:
        with engine.begin() as conexao:
            if conexao.execute(consulta, {"cpf": cpfUsuario}).first() is not None:
                return render_template("cpf_ja_registrado.html"), 409

            nomeUsuario = request.form.get("nome", "").strip()
            # IP_LOCAL e descoberto em tempo real (ver obterIpLocal()) -- nao
            # e mais 192.168.4.1 (esse e o gateway do SoftAP temporario do
            # totem no boot, ver telaBootConfiguracao; nao e onde o sites.py
            # roda).
            # token_urlsafe(6) (8 caracteres), nao (32) (43 caracteres): o
            # link inteiro vira um QR no totem de comida, e 43 caracteres de
            # token empurravam o QR de 29 para 37 modulos -- grande demais pra
            # caber na tela de 128 px numa escala que a camera de um celular
            # consiga ler. 48 bits de entropia, e ainda por cima so valem
            # casados com o CPF certo (ver buscarUsuarioDoLink).
            link = f"http://{IP_LOCAL}:5000/loja?id=" + token_urlsafe(6) + cpfUsuario
        
    
    except IntegrityError:
        return "Nao foi possivel gravar o cadastro no banco de dados.", 500
    except SQLAlchemyError:
        return "Nao foi possivel gravar o cadastro no banco de dados.", 500

    session["cpf"] = cpfUsuario
    session["link"] = link
    session["nome"] = nomeUsuario
    session["telefone"] = telefoneUsuario
    session["email"] = emailUsuario
    
    cpfAtual = cpfUsuario

    return redirect("/rfid", code=303)
def tratarDadosRfid():
    global leituraRFID

    if "cpf" not in session:
        return {"estado": "erro", "mensagem": "Faca o login novamente."}, 401
    
    if session.get("rfid"):
        return {"estado": "sucesso", "mensagem": "RFID registrado com sucesso."}
    if leituraRFID is None:
        return {"estado": "aguardando"}

    uid = leituraRFID
    try:
        with engine.begin() as conexao:
            consulta = text('SELECT cpf FROM "clientes" WHERE rfid = :rfid')
            
            if conexao.execute(consulta, {"rfid": uid}).first() is not None:
                leituraRFID = None
                return {"estado": "erro", "mensagem": "RFID ja cadastrado. Aproxime outro cartao."}, 409
            

            comando = text('INSERT INTO "clientes" (nome, cpf, celular, email, link, rfid) '
            "VALUES (:nome, :cpf, :telefone, :email, :link, :rfid)")
            resultado = conexao.execute(comando, {"nome": session["nome"], "cpf": session["cpf"], "telefone": session.get("telefone", ""), "email": session.get("email", ""), "link": session["link"], "rfid": uid})

    except IntegrityError:
        leituraRFID = None
        print("409-3")
        return {"estado": "erro", "mensagem": "Nao foi possivel registrar este RFID. Tente outro cartao."}, 409
    except SQLAlchemyError:
        return {"estado": "erro", "mensagem": "Erro ao gravar RFID no banco. Tentando novamente..."}, 500

    session["rfid"] = uid
    leituraRFID = None
    return {"estado": "sucesso", "mensagem": "RFID registrado com sucesso."}

@app.route("/editar", methods=["GET"])
def editar():
    usuariosPorPagina = 10
    pagina = max(1, request.args.get("pagina", default=1, type=int))

    try:
        with engine.connect() as conexao:
            totalUsuarios = conexao.execute(text('SELECT COUNT(*) FROM "clientes"')).scalar_one()
            totalPaginas = max(1, (totalUsuarios + usuariosPorPagina - 1) // usuariosPorPagina)
            pagina = min(pagina, totalPaginas)
            usuarios = conexao.execute(
                text('SELECT id, nome, cpf FROM "clientes" ORDER BY nome, cpf LIMIT :limite OFFSET :inicio'),
                {"limite": usuariosPorPagina, "inicio": (pagina - 1) * usuariosPorPagina},
            ).mappings().all()
    except SQLAlchemyError:
        return "Nao foi possivel listar os usuarios. Tente novamente.", 500

    return render_template(
        "editar.html", usuarios=usuarios, pagina=pagina, totalPaginas=totalPaginas,
    )
@app.route("/editar/<cpf>", methods=["GET", "POST"])
def editarUsuario(cpf):
    try:
        with engine.begin() as conexao:
            usuario = conexao.execute(
                text('SELECT nome, cpf, celular, email FROM "clientes" WHERE cpf = :cpf'),
                {"cpf": cpf},
            ).mappings().first()

            if usuario is None:
                return "Usuario nao encontrado.", 404

            if request.method == "POST":
                dados = {campo: request.form.get(campo, "").strip()
                         for campo in ("nome", "cpf", "telefone", "email")}
                
                if not dados["nome"]:
                    return "Informe o nome.", 400
                if not dados["telefone"]:
                                    return "Informe o telefone.", 400
                if not dados["email"]:
                                    return "Informe o email.", 400
                if not CPF().validate(dados["cpf"]):
                    return render_template("cpf_invalido.html"), 400

                dados["cpf_original"] = cpf
                conexao.execute(
                    text('UPDATE "clientes" SET nome = :nome, cpf = :cpf, '
                         'celular = :telefone, email = :email WHERE cpf = :cpf_original'),
                    dados,
                )
    except IntegrityError:
        return "Nao foi possivel salvar. Verifique se o CPF ja esta cadastrado.", 409
    except SQLAlchemyError:
        return "Nao foi possivel salvar o usuario. Tente novamente.", 500

    if request.method == "POST":
        return redirect("/editar", code=303)
    return render_template("editar_usuario.html", usuario=usuario)
@app.route("/remover/<cpf>", methods=["POST"])
def remover(cpf):
    try:
        with engine.begin() as conexao:
            conexao.execute(
                text('DELETE FROM "clientes" WHERE cpf = :cpf'),
                {"cpf": cpf},
            )
    except SQLAlchemyError:
        return "Nao foi possivel remover o usuario. Tente novamente.", 500

    return redirect("/editar", code=303)


@app.route("/",  methods=["GET"])
def inicio():
    return render_template("login.html")
@app.route("/rfid", methods=["GET", "POST"])
def consultarRFID():
    if request.method == "POST":
        return tratarDadosRfid()
    if "cpf" not in session:
        return redirect("/")
    return render_template("registro_rfid.html")
@app.route("/cancel", methods=["POST"])
def cancelarCadastro():
    global leituraRFID

    if "cpf" not in session:
        return redirect("/", code=303)
    
    try:
        with engine.begin() as conexao:
            conexao.execute(
                text('DELETE FROM "clientes" WHERE cpf = :cpf'),
                {"cpf": session["cpf"]},
            )
    except SQLAlchemyError:
        return "Nao foi possivel cancelar o cadastro. Tente novamente.", 500
    
    session.pop("cpf", None)
    session.pop("rfid", None)
    leituraRFID = None
    return redirect("/", code=303)

# ///////gabriel/////// semana 2: cardapio vindo do banco (/loja) e registro de consumo
def formatarReais(centavos):
    # 2500 centavos -> "R$ 25,00"
    return f"R$ {centavos / 100:.2f}".replace(".", ",")
def buscarProdutos():
    with engine.connect() as conexao:
        linhas = conexao.execute(
            text('SELECT id AS codigo, nome, preco FROM "produtos" ORDER BY id')
        ).all()

    produtos = []
    for linha in linhas:
        produtos.append({
            "codigo": linha.codigo,
            "nome": linha.nome,
            "preco": linha.preco,
            "precoTexto": formatarReais(linha.preco),
        })
    return produtos
def buscarUsuarioDoLink(idLink):
    # O id do link e o token + CPF (11 digitos), entao o CPF sao os 11 ultimos caracteres.
    cpf = idLink[-11:]
    with engine.connect() as conexao:
        usuario = conexao.execute(
            text('SELECT nome, cpf, link FROM "clientes" WHERE cpf = :cpf'),
            {"cpf": cpf},
        ).first()

    if usuario is None or not usuario.link.endswith("id=" + idLink):
        return None
    return usuario
def calcularDivida(cpf):
    with engine.connect() as conexao:
        linha = conexao.execute(
            text('SELECT SUM(quantidade * preco) FROM "consumos" '
                 'WHERE cpf = :cpf AND pagou = FALSE'),
            {"cpf": cpf},
        ).first()

    if linha[0] is None:
        return 0
    return linha[0]
@app.route("/loja", methods=["POST"])
def tratarPedido():
    idLink = request.args.get("id", "")
    voltar = "/loja?id=" + idLink

    try:
        usuario = buscarUsuarioDoLink(idLink)
        if usuario is None:
            return render_template("pedido_invalido.html", mensagem="Link de cardápio inválido.", voltar=None), 404

        produtos = buscarProdutos()
        itensPedido = []
        totalPedido = 0
        for produto in produtos:
            quantidade = request.form.get("item" + str(produto["codigo"]), "0").strip()
            if not quantidade.isdigit():
                return render_template("pedido_invalido.html", mensagem="Quantidade inválida.", voltar=voltar), 400

            quantidade = int(quantidade)
            if quantidade > 0:
                subtotal = quantidade * produto["preco"]
                itensPedido.append({
                    "codigo": produto["codigo"],
                    "nome": produto["nome"],
                    "quantidade": quantidade,
                    "preco": produto["preco"],
                    "precoTexto": produto["precoTexto"],
                    "subtotalTexto": formatarReais(subtotal),
                })
                totalPedido += subtotal

        if len(itensPedido) == 0:
            return render_template("pedido_invalido.html", mensagem="Nenhum item foi escolhido.", voltar=voltar), 400

        with engine.begin() as conexao:
            for item in itensPedido:
                conexao.execute(
                    text('INSERT INTO "consumos" (cpf, codigo_produto, quantidade, preco, pagou) '
                         "VALUES (:cpf, :codigo, :quantidade, :preco, FALSE)"),
                    {"cpf": usuario.cpf, "codigo": item["codigo"],
                     "quantidade": item["quantidade"], "preco": item["preco"]},
                )

        divida = calcularDivida(usuario.cpf)

    except SQLAlchemyError as erro:
        print(erro, flush=True)  # o motivo real do erro aparece no terminal
        return "Nao foi possivel registrar o pedido no banco de dados.", 500

    return render_template(
        "pedido_confirmado.html",
        nome=usuario.nome,
        itens=itensPedido,
        total=formatarReais(totalPedido),
        divida=formatarReais(divida),
        voltar=voltar,
    )


@app.route("/loja", methods=["GET"])
def mostrarCardapio():
    idLink = request.args.get("id", "")
    try:
        usuario = buscarUsuarioDoLink(idLink)
        if usuario is None:
            return render_template("pedido_invalido.html", mensagem="Link de cardápio inválido.", voltar=None), 404
        produtos = buscarProdutos()
    except SQLAlchemyError as erro:
        print(erro, flush=True)  # o motivo real do erro aparece no terminal
        return "Nao foi possivel acessar o banco de dados.", 500

    return render_template("loja.html", nome=usuario.nome, produtos=produtos)


# ///////gabriel/////// semana 1: cadastro e listagem de produtos pelo site (so o organizador)
# Assim o cardapio nao depende de INSERT feito na mao no Beekeeper.
def mostrarProdutos(erro=None, status=200):
    produtos = []
    try:
        produtos = buscarProdutos()
    except SQLAlchemyError as erroBanco:
        print(erroBanco, flush=True)
        erro = "Não foi possível ler os produtos no banco de dados."
        status = 500

    return render_template("produtos.html", produtos=produtos, erro=erro), status
def tratarProduto():
    if request.form.get("acao") == "remover":
        codigo = request.form.get("codigo", "")
        if codigo.isdigit():
            try:
                with engine.begin() as conexao:
                    conexao.execute(
                        text('DELETE FROM "produtos" WHERE id = :codigo'),
                        {"codigo": int(codigo)},
                    )
            except SQLAlchemyError as erro:
                print(erro, flush=True)
                return mostrarProdutos("Não foi possível remover o produto.", 500)
        return redirect("/produtos", code=303)

    nome = request.form.get("nome", "").strip()[:60]
    try:
        # O preco e digitado em reais ("25,90") e guardado em centavos (2590).
        preco = round(float(request.form.get("preco", "").replace(",", ".")) * 100)
    except (ValueError, OverflowError):
        preco = 0

    if nome == "" or preco <= 0 or preco > 1000000:
        return mostrarProdutos("Informe o nome e um preço entre R$ 0,01 e R$ 10.000,00.", 400)

    try:
        with engine.begin() as conexao:
            # O codigo do novo produto e o maior codigo atual + 1.
            conexao.execute(
                text('INSERT INTO "produtos" (id, nome, preco) '
                     'VALUES ((SELECT COALESCE(MAX(id), 0) + 1 FROM "produtos"), :nome, :preco)'),
                {"nome": nome, "preco": preco},
            )
    except SQLAlchemyError as erro:
        print(erro, flush=True)
        return mostrarProdutos("Não foi possível gravar o produto no banco de dados.", 500)

    return redirect("/produtos", code=303)
@app.route("/produtos", methods=["GET", "POST"])
def paginaProdutos():
    # Usa o mesmo login do organizador da pagina /avisos.
    if not session.get("admin"):
        if request.method == "POST":
            if request.form.get("usuario") == ADMIN_USUARIO and request.form.get("senha") == ADMIN_SENHA:
                session["admin"] = True
            return redirect("/produtos", code=303)
        return render_template("admin_login.html", destino="/produtos")

    if request.method == "POST":
        return tratarProduto()
    return mostrarProdutos()


def verificarTabelas():
    # Ao ligar o servidor, mostra no terminal se alguma tabela ou coluna esta diferente do esperado.
    testes = {
        "clientes": 'SELECT nome, cpf, link, rfid FROM "clientes" LIMIT 1',
        "produtos": 'SELECT id, nome, preco FROM "produtos" LIMIT 1',
        "consumos": 'SELECT id, cpf, codigo_produto, quantidade, preco, pagou, payment_id FROM "consumos" LIMIT 1',
    }
    for tabela, consulta in testes.items():
        try:
            with engine.connect() as conexao:
                conexao.execute(text(consulta)).all()
            print(f"Tabela {tabela}: ok", flush=True)
        except SQLAlchemyError as erro:
            print(f"Tabela {tabela}: ERRO -> {getattr(erro, 'orig', erro)}", flush=True)


if __name__ == "__main__":
    verificarTabelas()
    try:
        # host="0.0.0.0": sem isso o Flask so aceita conexao vinda da propria
        # maquina (bind default e 127.0.0.1) -- ninguem na rede do evento,
        # nem o celular de ninguem, conseguiria abrir o link do cardapio.
        app.run(host="0.0.0.0", debug=True, port=5000, use_reloader=False)
    finally:
        mqtt.disconnect()
        threadMQTT.join(timeout=2)
