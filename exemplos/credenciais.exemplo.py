# Modelo de src/credenciais/credenciais.py (o de verdade esta no .gitignore).
#
# Copie para src/credenciais/credenciais.py e preencha. Isso e o lado Python
# (sites.py / sites_nebu.py), separado do credenciais.h do ESP32.

# Postgres do time. BD_TIPO e o driver do SQLAlchemy ("postgresql+psycopg").
# O sites.py roda ALTER TABLE ... ADD COLUMN IF NOT EXISTS no startup, que e
# sintaxe so de Postgres -- contra SQLite ele quebra na primeira linha.
# BD_TIPO = None desliga o banco (o app sobe, as paginas que consultam quebram).
BD_TIPO = "postgresql+psycopg"
BD_HOST = ""
BD_PORTA = 5432
BD_NOME = ""
BD_USUARIO = ""
BD_SENHA = ""

# Mesmo broker do firmware (mqtt.janks.dev.br:1883). O id tem que ser diferente
# do que os totens usam: dois clientes com o mesmo id se derrubam no broker.
MQTT_CLIENTE_ID = "sites-py"
MQTT_USUARIO = ""
MQTT_SENHA = ""

# Login da pagina /avisos (organizador).
ADMIN_USUARIO = ""
ADMIN_SENHA = ""
