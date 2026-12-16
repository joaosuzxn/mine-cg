# Makefile do jogo: compila src/*.c e src/*/*.c (um módulo por pasta de domínio) para $(BUILD)/mine ($(BUILD)/mine.exe no Windows).
#
#   make                  compila (BUILD=build por padrão)
#   make BUILD=/caminho   compila para outra pasta, fora do repositório
#   make DEFS=-DS11_SEM_AUDIO     acrescenta macros (também DEMO_*, USA_LISTAS=0, ...)
#   make variantes        compila cada variante em BUILD/var-<nome>, exigindo zero aviso
#   make check-cabecalhos nenhum .h pode definir variável nem função static (cada .c
#                         ganharia a sua cópia e os módulos divergiriam em silêncio)
#   make check-funcoes    as funções definidas em src/*.c e src/*/*.c têm de ser as do mine.c
#                         original (commit-base), ajustadas por FUNCOES_NOVAS e
#                         FUNCOES_REMOVIDAS
#   make clean            apaga BUILD
#
# O jogo lê atlas.ppm, assets/ e sons/ da pasta atual: rode sempre da raiz do projeto.

CC     ?= cc
BUILD  ?= build
DEFS   ?=
# -std=c99 vale para o jogo; a miniaudio, de terceiros, compila sem ele (ver abaixo)
STD    ?= -std=c99
CFLAGS  = $(STD) -Wall -Wextra -MMD -MP -I src -I . $(DEFS)

# Plataforma: Windows (MinGW), macOS ou Linux, com as bibliotecas de cada uma
ifeq ($(OS),Windows_NT)
  # O make já define CC=cc, e o MinGW-w64 só tem gcc.exe; sem isso o link falha no Windows
  ifeq ($(origin CC),default)
    CC = gcc
  endif
  EXE   = $(BUILD)/mine.exe
  LIBS  = -lglew32 -lfreeglut -lopengl32 -lglu32 -lwinmm -lole32 -luuid -lm
  RECURSO = $(BUILD)/obj/mine.res.o
else
  EXE   = $(BUILD)/mine
  RECURSO =
  ifeq ($(shell uname -s),Darwin)
    LIBS = -framework OpenGL -framework GLUT -framework ApplicationServices -lpthread -lm
  else
    LIBS = -lGLEW -lGL -lGLU -lglut -lm -lpthread -ldl
  endif
endif

FONTES  = $(wildcard src/*.c src/*/*.c)
OBJETOS = $(patsubst src/%.c,$(BUILD)/obj/%.o,$(FONTES)) $(RECURSO)

# Commit com o mine.c original, referência do check-funcoes
BASE ?= c8e467b
FUNCOES_NOVAS     ?= fumacaDasTochas moveCorpo atualizaParticulas cogumeloEm alturaDaTela limitesCelula blocoDoCatalogoEm espacoDaBarraEm abreCatalogo cliqueCatalogo desenhaCatalogo cercaLigaCom ligacoesDaCerca caixasDeDesenhoDaCerca caixasDeColisaoDaCerca poeCaixa braco ehCerca topoDaCercaTocada topoDeApoio raioAcertaCerca arestasDaCaixa facesDaCerca recuoDaCamera ehTocha tochaDaFace apoioDaTocha apoioAceitaTocha caixaDaTocha facesDaTocha soltaTochasSemApoio raioAcertaTocha inundaGrade mediaDoCanto calculaLuzDoPedaco sujaLuzEmVolta atualizaLuz nivelDeLuz nivelBrutoDeLuz corDaLuz ligaLuzDasTochas desligaLuzDasTochas tipoTexturizado corDoVertice corDaCelula passoDeInimigo golpeiaInimigo tipoParaSurgir numInimigosDoTipo inimigoDoTipo inimigoSobORaio atacaAlvo algumInimigoPreso desenhaInimigos esvaziaInimigos feriJogador caixaDoTipo criaDoTipo caminhoDaVariante volumePelaDistancia tocaNaPiscina tocaVarNaPiscina s11_explosao s11_pavio s11_arco s11_flecha_crava tiraBloco fereInimigo criaExplosivo removeExplosivo avancaPavio atualizaExplosivos fereExplosivo atacaExplosivo desenhaExplosivo danoDaExplosao celulaExplode distanciaEEmpurrao abreEsfera explode segmentoContraBlocos atiraFlecha direcaoDaFlecha removeFlecha atualizaFlechas desenhaFlechas criaArqueiro removeArqueiro movimentoDoArqueiro atualizaArqueiros fereArqueiro atacaArqueiro desenhaArqueiro temVisada iniciaInimigo golpeiaComEmpurrao direcaoDoGolpeDoJogador alteracaoCabe reaplicaAlteracoes espalhaPosicao casaDaPosicao umidadeEm fatorWepinky ehWepinky ehPlanta arvoreRosaEm planosCruzados plantaTemApoio soltaPlantasSemApoio alteracoesCabem aproximaWepinky lerpf corDaAguaTurva corpoNaAgua proximoEstadoBatom aguaPerto colunaComAgua aguaMaisPerto criaBatom removeBatom surgeBatons deveSumir passoNaAgua giraAte atualizaBatons fereBatom atacaBatom desenhaBatom tocaDuasNaPiscina s11_batom_bote s11_batom_golpe s11_wepinky desenhaIconePlanta ehFerramenta ferramentaNaMao ehDePedra tempoDeQuebra danoDoGolpe iniciaGolpe avancaGolpe forcaDoGolpe desenhaFerramenta desenhaMaoPrimeiraPessoa atualizaQuebra preparaRachaduras desenhaRachaduras s11_lasca s11_tiro s11_recarga atira avancaPistola quantoFaltaRecarregar desenhaClarao escreveComSombra desenhaIconeFerramenta danoDeQueda atualizaQueda s11_queda s11_vitoria mostraTela desenhaObjetivo desenhaTelaFinal objetivoCumprido contaResgate contaPerda atualizaObjetivo reiniciaObjetivo regiaoDe lugarServe fabricaDaRegiao naAreaDaFabrica distanciaAFabrica buscaFabrica fabricaPerto procuraFabrica moedorDaLinha moedorInteiro consertaMoedores colunaDaFabrica constroiFabrica tipoAlterado batomGiganteEm frascoGiganteEm avancaLinha posicaoNaLinha linhaFunciona glitter andaLivre atualizaPerfuminhos moedorQuebrado esvaziaPerfuminhos desenhaPerfuminho desenhaRolos desenhaPerfuminhos surgeGuarda alternaCamera s11_moedor s11_perfuminho rumoDoAlvo inicializaVento ligaVento desligaVento pesoDoVento origemDoVento
FUNCOES_REMOVIDAS ?=

# Variantes que têm de compilar sem aviso: "nome=macros" (separa no primeiro =)
VARIANTES = padrao= \
            sem-audio=-DS11_SEM_AUDIO \
            ui-matrix-only=-DDEMO_UI_MATRIX_ONLY=1 \
            ui-fixed-bar=-DDEMO_UI_FIXED_BAR=1 \
            ui-raw-mouse-y=-DDEMO_UI_RAW_MOUSE_Y=1 \
            ui-pause-clock=-DDEMO_UI_PAUSE_CLOCK=1 \
            pcg-rand=-DDEMO_PCG_RAND=1 \
            pcg-local=-DDEMO_PCG_LOCAL=1 \
            pcg-trunca=-DDEMO_PCG_TRUNCA=1 \
            sem-listas=-DUSA_LISTAS=0 \
            raio-3=-DRAIO_PEDACOS=3

# Cabeçalhos dispensados do check-cabecalhos (nenhum: o declaracoes.h provisório acabou)
CABECALHOS_ISENTOS =

.PHONY: all clean variantes check-cabecalhos check-funcoes

all: $(EXE)

$(EXE): $(OBJETOS)
	$(CC) $(OBJETOS) -o $@ $(LIBS)

$(BUILD)/obj/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# A miniaudio usa recursos de POSIX que o modo estrito do C99 esconde no Linux
$(BUILD)/obj/miniaudio_impl.o: STD =

$(BUILD)/obj/mine.res.o: mine.rc resource.h assets/minecraft.ico
	@mkdir -p $(BUILD)/obj
	windres mine.rc -O coff -o $@

clean:
	rm -rf $(BUILD)

variantes:
	@set -e; falhou=0; \
	for v in $(VARIANTES); do \
	  nome=$${v%%=*}; macros=$${v#*=}; \
	  saida=$$($(MAKE) --no-print-directory BUILD=$(BUILD)/var-$$nome DEFS="$$macros" 2>&1) || { echo "$$saida"; echo "FALHOU: $$nome"; falhou=1; continue; }; \
	  n=$$(printf '%s\n' "$$saida" | grep -c 'warning:' || true); \
	  if [ "$$n" != 0 ]; then printf '%s\n' "$$saida" | grep -A3 'warning:'; echo "AVISOS ($$n): $$nome"; falhou=1; \
	  else echo "ok  $$nome  (0 avisos)"; fi; \
	done; exit $$falhou

# --- Checagens -----------------------------------------------------------------------
# Um mesmo awk lê o C sem comentários, textos e linhas do pré-processador, junta cada
# declaração do escopo de arquivo (o que está entre chaves vira {}) e, conforme `modo`:
#   cab: aponta variável definida ou função static (não inline) / definida em .h
#   fun: lista o nome de cada função definida
define AWK_C
function fim(def,   s, ini, nome, p) {
  s = stmt; gsub(/^ +| +$$/, "", s); stmt = ""
  if (s == "") return
  if (modo == "fun") {
    if (def) { p = index(s, "("); nome = substr(s, 1, p - 1); sub(/ +$$/, "", nome)
               match(nome, /[A-Za-z_0-9]+$$/); print substr(nome, RSTART) }
    return
  }
  if (s ~ /^(extern|typedef)([^A-Za-z_0-9]|$$)/) return
  if (s ~ /^(static +)?inline([^A-Za-z_0-9]|$$)/) return
  if (def) { print arq ":" linha ": função definida em .h (só static inline): " s; return }
  if (s ~ /\{\}$$/ && s ~ /^(struct|union|enum)([^A-Za-z_0-9]|$$)/) return
  if (s ~ /\(/) { if (s ~ /^static([^A-Za-z_0-9]|$$)/) print arq ":" linha ": função static em .h: " s; return }
  if (s ~ /^static +const([^A-Za-z_0-9]|$$)/) return
  print arq ":" linha ": definição de variável em .h: " s
}
FNR == 1 { depth = 0; incom = 0; cont = 0; stmt = ""; arq = FILENAME }
{
  if (cont) { cont = ($$0 ~ /\\$$/); next }
  if (!incom && $$0 ~ /^[ \t]*#/) { cont = ($$0 ~ /\\$$/); next }
  n = length($$0); i = 1; mod = 0
  while (i <= n) {
    c = substr($$0, i, 1); c2 = substr($$0, i, 2)
    if (incom)            { if (c2 == "*/") { incom = 0; i++ } }
    else if (c2 == "/*")  { incom = 1; i++ }
    else if (c2 == "//")  { break }
    else if (c == "\"" || c == "'") {
      q = c; i++
      while (i <= n && substr($$0, i, 1) != q) { if (substr($$0, i, 1) == "\\") i++; i++ }
      if (depth == 0) stmt = stmt " 0 "
    }
    else if (c == "{") { if (depth == 0) stmt = stmt "{"; depth++ }
    else if (c == "}") {
      depth--
      if (depth == 0) {
        stmt = stmt "}"
        s = stmt; sub(/\{\}$$/, "", s)
        if (s ~ /\(/ && s !~ /=/ && s !~ /^ *typedef/ && s !~ /^ *(struct|union|enum) *[A-Za-z_0-9]* *$$/) fim(1)
      }
    }
    else if (depth == 0) {
      if (c == ";") fim(0)
      else { if (stmt ~ /^ *$$/ && c !~ /[ \t]/) linha = FNR; stmt = stmt (c ~ /[ \t]/ ? " " : c) }
    }
    i++
  }
  if (depth == 0) stmt = stmt " "
}
endef
export AWK_C

check-cabecalhos:
	@lista=$$(ls src/*.h src/*/*.h 2>/dev/null | grep -v -x -F "$$(printf '%s\n' $(CABECALHOS_ISENTOS))" || true); \
	if [ -z "$$lista" ]; then echo "check-cabecalhos: nenhum cabeçalho para checar"; exit 0; fi; \
	r=$$(LC_ALL=C awk -v modo=cab "$$AWK_C" $$lista); \
	if [ -n "$$r" ]; then printf '%s\n' "$$r"; echo "check-cabecalhos: FALHOU"; exit 1; fi; \
	echo "check-cabecalhos: ok ($$(echo $$lista | wc -w | tr -d ' ') cabeçalhos; isentos: $(CABECALHOS_ISENTOS))"

check-funcoes:
	@tmp=$$(mktemp -d); \
	git show $(BASE):mine.c > $$tmp/base.c || { echo "check-funcoes: sem $(BASE):mine.c"; exit 1; }; \
	LC_ALL=C awk -v modo=fun "$$AWK_C" $$tmp/base.c | sort > $$tmp/base.txt; \
	( cat $$tmp/base.txt | grep -v -x -F "$$(printf '%s\n' $(FUNCOES_REMOVIDAS) _nada_)" ; printf '%s\n' $(FUNCOES_NOVAS) ) | grep -v '^$$' | sort > $$tmp/esperado.txt; \
	LC_ALL=C awk -v modo=fun "$$AWK_C" src/*.c src/*/*.c | sort > $$tmp/atual.txt; \
	rc=0; \
	dup=$$(uniq -d $$tmp/atual.txt); \
	if [ -n "$$dup" ]; then echo "definidas mais de uma vez:"; echo "$$dup"; rc=1; fi; \
	if ! diff $$tmp/esperado.txt $$tmp/atual.txt > $$tmp/dif.txt; then echo "diferença (< esperado, > atual):"; cat $$tmp/dif.txt; rc=1; fi; \
	if [ $$rc = 0 ]; then echo "check-funcoes: ok ($$(wc -l < $$tmp/atual.txt | tr -d ' ') funções, iguais ao $(BASE) menos/mais as listas)"; else echo "check-funcoes: FALHOU"; fi; \
	rm -rf $$tmp; exit $$rc

-include $(OBJETOS:.o=.d)
