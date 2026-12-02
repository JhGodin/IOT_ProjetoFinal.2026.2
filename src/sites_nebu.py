from flask import request, redirect, render_template, session
from sqlalchemy import text

from credenciais.credenciais import ADMIN_USUARIO, ADMIN_SENHA

avisoAtual = None


def registrarNebu(app, mqtt, engine):
    def buscarTotens():
        with engine.connect() as conexao:
            linhas = conexao.execute(
                text('SELECT id, tipo FROM "totens" ORDER BY tipo, id')
            ).all()
        return [{"id": linha.id, "tipo": linha.tipo} for linha in linhas]

    def tratarLoginAdmin():
        if request.form.get("usuario") != ADMIN_USUARIO or request.form.get("senha") != ADMIN_SENHA:
            return redirect("/avisos", code=303)

        session["admin"] = True
        return redirect("/avisos", code=303)

    def tratarAviso():
        global avisoAtual

        if request.form.get("acao") == "limpar":
            # avisoAtual so vive na memoria deste processo: depois de um restart
            # do sites.py ele volta None, e os topicos retidos continuariam no
            # broker -- o aviso voltaria pra tela a cada reconexao do totem.
            # Sem memoria do que foi mandado, limpa todos os totens conhecidos.
            alvos = avisoAtual["totens"] if avisoAtual else [totem["tipo"] for totem in buscarTotens()]
            for tipo in alvos:
                mqtt.publish(f"totem/{tipo}/aviso", payload="", qos=1, retain=True)
            avisoAtual = None
            return redirect("/avisos", code=303)

        titulo = request.form.get("titulo", "").strip()
        corpo = request.form.get("corpo", "").strip()
        # O tipo escolhido entra no nome do topico, e vem do formulario: aceita
        # so os que estao mesmo na tabela totens.
        tiposConhecidos = {totem["tipo"] for totem in buscarTotens()}
        totens = [tipo for tipo in request.form.getlist("totens") if tipo in tiposConhecidos]

        # Endereca por TIPO (totem/entrada/aviso), nao pelo totens.id: todo
        # totem se registra com o "id":1 de enfeite e a dedup e o UNIQUE em
        # tipo, entao id nao distingue ninguem. Um totem de cada tipo por vez,
        # que e o que o firmware assina (FORMATO_TOPICO_AVISO em equipe_mqtt.h).
        for tipo in totens:
            mqtt.publish(f"totem/{tipo}/aviso", payload=f"{titulo}\n{corpo}",
                         qos=1, retain=True)

        avisoAtual = {"titulo": titulo, "corpo": corpo, "totens": totens}
        return redirect("/avisos", code=303)

    @app.route("/avisos", methods=["GET", "POST"])
    def avisos():
        if not session.get("admin"):
            if request.method == "POST":
                return tratarLoginAdmin()
            return render_template("admin_login.html")

        if request.method == "POST":
            return tratarAviso()

        totens = buscarTotens()
        chamados = []
        if avisoAtual:
            tiposChamados = set(avisoAtual["totens"])
            chamados = [totem for totem in totens if totem["tipo"] in tiposChamados]

        return render_template("avisos.html", aviso=avisoAtual, totens=totens, chamados=chamados)

    @app.route("/avisos/sair", methods=["POST"])
    def sairAdmin():
        session.pop("admin", None)
        return redirect("/avisos", code=303)
