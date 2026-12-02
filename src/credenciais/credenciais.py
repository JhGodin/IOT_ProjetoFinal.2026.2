# PLACEHOLDER local, so para testar a renderizacao do site no navegador.
# SQLite local (nao e o banco do time) e MQTT apontando pro nada -- tudo bem,
# o cliente MQTT conecta em thread separada e nao trava o Flask se falhar.

BD_TIPO = "postgresql"
BD_HOST = "postgresql.janks.dev.br"
BD_PORTA = 5432
BD_NOME = "projeto"
BD_USUARIO = "iot"
BD_SENHA = "pepcon-garton"

MQTT_CLIENTE_ID = "sites-local-teste"
MQTT_USUARIO = "aula"
MQTT_SENHA = "zowmad-tavQez"

ADMIN_USUARIO = "admin"
ADMIN_SENHA = "admin"
