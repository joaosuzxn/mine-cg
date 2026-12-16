# minecraft-cg

![Demonstração: menu principal; o início com a casinha de vidro e a fogueira soltando fumaça; um ponto distante do mundo gerado, com montanhas nevadas; um lago com praia, onde o personagem quebra blocos, que soltam fragmentos, monta uma torre de pedra e pula; a noite no início, com zumbis sob a lâmpada e corações se esvaziando; e o menu de pausa](midia/demo-mundo-procedural.webp)

O vídeo não tem som; o áudio da semana 11 só se ouve rodando o jogo.

Um jogo no estilo Minecraft feito em C com OpenGL, como material da disciplina de Computação Gráfica. Quase tudo usa o pipeline fixo; só a água, a fogueira e o vento nas folhas usam shaders GLSL.

O código do jogo fica em [`src/`](src/), dividido em um arquivo por assunto (cada `.c` com o seu `.h`), agrupados em pastas por domínio: `render/`, `mundo/`, `entidades/`, `sistemas/` e `interface/`, todo comentado para ser lido do começo ao fim; o [`Makefile`](Makefile) compila tudo. O único outro código é o [`miniaudio.h`](miniaudio.h), biblioteca de áudio de terceiros (domínio público ou MIT-0), de um arquivo só.

## Arquivos do código

Todo `.c` de `src/` começa incluindo `jogo.h`. Cada módulo mora na pasta do seu domínio (`render/`, `mundo/`, `entidades/`, `sistemas/`, `interface/`) e é incluído com o caminho a partir de `src/`, como em `#include "mundo/mundo.h"`. Os arquivos estão na ordem em que o jogo é lido: do bloco até a tela.

| Arquivo | Conteúdo | Aula |
|---|---|---|
| `jogo.h` | Constantes, tipos de bloco, tamanho do mundo e dos pedaços, parâmetros do terreno, medidas do personagem, macros `DEMO_*`, includes de cada plataforma | todas |
| `render/bloco.c` | Cor e célula do atlas de cada face, faces ocultas, desenho do cubo e da cerca | 1 a 4, texturas |
| `render/texturas.c` | Leitor de PPM, atlas, texturas da interface, texturas procedurais (tecla X), shaders da água, do fogo e do vento nas folhas | texturas, shaders |
| `render/render.c` | `Render render`: atlas, texturas procedurais e shaders. Passadas de desenho, display lists por pedaço, fila ordenada de semitransparentes, billboards, plantas e itens como imagem | texturas, 8, 12 |
| `render/iluminacao.c` | `Demonstracao demo`: estado da tecla I. Luz, materiais, sombreamento e a demonstração isolada (tecla I) | iluminação |
| `mundo/geracao.c` | Função de espalhamento, ruído de valor com oitavas, altura do terreno, vegetação | 12 |
| `mundo/mundo.c` | `Mundo mundo`: pedaços e semente. Pedaços gerados e descartados, `blocoNoMundo` / `colocaBloco`, casinha de vidro, árvores, árvores de cogumelo, nuvens | 12 |
| `mundo/alteracoes.c` | `Alteracoes alteracoes`: o que o jogador quebrou e colocou, achado por tabela de espalhamento e reaplicado a cada pedaço gerado. Até 65536 posições; cheio, quebrar, colocar e explodir em lugar novo são recusados e o título avisa (`-DMAX_ALTERACOES=64` mostra o limite) | 12 |
| `mundo/fabrica.c` | A fábrica do WePinky: em que ponto de cada região de 64 x 64 ela fica (função da semente), a construção pedaço a pedaço e os moedores | 12 |
| `mundo/corpo.c` | `Corpo`, o corpo comum de tudo que se move: colisão por caixa alinhada aos eixos e movimento com colisão (`moveCorpo`); a gravidade fica em quem chama | 5, 9 |
| `mundo/cerca.c` | Formato da cerca: com quem ela se liga e as caixas de desenho, colisão e mira | 5, 9 |
| `entidades/jogador.c` | `Jogador jogador`: corpo, vida, barra de itens e caminhada. Posição e vida do personagem, `moveJogador`, dano de queda, morrer e reaparecer, personagem articulado | 5 |
| `entidades/ferramentas.c` | A picareta e a glock: tempo de quebra de cada bloco, dano, tiro, pente e recarga, e o desenho delas na mão (nas duas câmeras), com o clarão do tiro | 5, 9 |
| `render/camera.c` | `Camera camera` e `Janela janela`. Projeção, olhar, primeira e terceira pessoa, janela | 1 a 5 |
| `render/ceu.c` | `Ceu ceu`: relógio do dia, cores e texturas dos astros. Ciclo de dia e noite, domo celeste, sol, lua, neblina, luz do dia, `ehNoite` | 8 |
| `mundo/tocha.c` | Formato da tocha: em pé no chão ou inclinada na parede, com o bloco que a apoia, as caixas de desenho e mira | 5, 9 |
| `mundo/luz.c` | Luz por bloco: inundação em largura numa grade, nível de cada bloco por pedaço, média nos cantos e cor por vértice | iluminação, 12 |
| `mundo/mira.c` | `Mira mira`: alvo do quadro e inimigo mirado. Raio da mira por percurso em grade, contorno, quebrar (segurando o botão, com rachaduras) e colocar blocos | 9 |
| `mundo/explosao.c` | A explosão: abre uma esfera de 3 blocos no terreno (poupa água, obsidiana e o fundo) e fere e empurra quem está a até 5 blocos | 9 |
| `entidades/itens.c` | `Itens itens`: lista de itens soltos. Itens soltos que caem e são recolhidos | 9 |
| `entidades/inimigos.c` | `Inimigos inimigos`: lista de zumbis e temporizadores. Zumbis: surgir, perseguir, dano e combate; também o coordenador dos quatro tipos de inimigo (surgimento, funções comuns, alvo da mira) | 9 |
| `entidades/explosivos.c` | `Explosivos explosivos`: o barril que persegue, acende o pavio a 2 blocos e explode em 1,5 s; desenho articulado | 9 |
| `entidades/arqueiros.c` | `Arqueiros arqueiros`: o esqueleto que mantém distância (aproxima-se além de 12 blocos, recua perto de 7), só atira com linha de visada e recarga de 2 s; desenho articulado com arco | 9 |
| `entidades/batons.c` | `Batons batons`: o batom gigante, guarda do WePinky; espreita no lago de perfume e no canal da fábrica só com os olhos de fora, dá o bote em quem chega perto da margem, sai atrás do jogador por 2 s e volta; máquina de estados pura (`proximoEstadoBatom`) e desenho em caixas | 9 |
| `entidades/perfuminhos.c` | `Perfuminhos perfuminhos`: os frasquinhos vivos na esteira, a queda no moedor, o resgate e os salvos que seguem o jogador | 9 |
| `entidades/flechas.c` | `Flechas flechas`: vetor fixo de flechas. Voo em arco com gravidade, acerto no jogador pelo segmento percorrido, cravar no bloco e sumir, desenho | 9 |
| `sistemas/audio.c` | `Audio`, `static` no próprio arquivo (só ele o lê). Sons dos eventos, passos e sons contínuos posicionais; a fachada `s11_*` | 11 |
| `sistemas/particulas.c` | `Particulas particulas`: vetor fixo e sorteio. Partículas: fragmentos, fumaça, faíscas, respingos, poeira, bolhas e confete, em vetor fixo | 11 |
| `sistemas/objetivo.c` | `Objetivo objetivo`: salvar os perfuminhos. Contagem de resgates e perdas, rumo da bússola, festa e vitória | 10 |
| `sistemas/entrada.c` | `Entrada entrada`: teclas e relógio do quadro. Teclado, mouse, cursor e atualização de cada quadro | 1 a 5 |
| `interface/interface.c` | `Interface ui`: estado do jogo, botões, imagens do menu e FPS. Estados do jogo, menus, botões, mira, barra de itens, corações, informações em tela | 10 |
| `main.c` | Desenho do quadro, contagem de FPS e `main` | 1 a 4 |
| `miniaudio_impl.c` | Compila a implementação da miniaudio (vazio com `-DS11_SEM_AUDIO`) | 11 |

### Como o estado está organizado

Cada módulo guarda o seu estado numa struct, com uma única instância global: `jogador.vida`, `mundo.semente`, `ceu.brilho`, `camera.yaw`. Quem quer saber de onde vem um valor lê o `.h` do módulo dono. O que se move (jogador, zumbi, item solto) tem um `Corpo` (`mundo/corpo.h`) e anda por `moveCorpo`, com a mesma colisão e a mesma gravidade para todos.

Para acrescentar algo novo: um módulo novo é um `.c` e um `.h` na pasta do seu domínio em `src/` (desenho em `render/`, terreno e colisão em `mundo/`, o que se move e vive em `entidades/`, áudio, partículas e entrada em `sistemas/`, telas 2D em `interface/`), com `#include "jogo.h"` na primeira linha do `.c` e o estado numa struct do módulo. Estado novo de módulo que já existe entra na struct dele. Se a coisa se move, ela leva um `Corpo`. A única exceção é o `Audio`, uma struct `static` dentro de `sistemas/audio.c`, porque nenhum outro arquivo a lê.

## O que tem no jogo

- Um mundo sem borda, gerado a partir de uma semente: colinas, picos nevados, lagos, praias, árvores, árvores de cogumelo, flores e, nas camadas mais fundas, minério de diamante.
- Perto do início, uma casinha de vidro, uma fogueira animada, duas nuvens e itens soltos para recolher.
- Um personagem no estilo do Minecraft, com gravidade e pulo, que quebra e coloca blocos.
- Um objetivo: **salvar os perfuminhos do moedor**. Na fábrica do WePinky, frasquinhos vivos andam em três esteiras rumo a três moedores; quem cai vira glitter, e outro aparece. Quebre o moedor (3 s com a picareta, 15 s sem) e o perfuminho da linha fica livre e segue você. Três salvos dão a vitória, com confete, fanfarra e uma tela com o tempo e os perdidos. Uma seta aponta a fábrica mais próxima e a distância. Morrer não zera a contagem; NOVA PARTIDA conserta os moedores (o resto do mundo fica como está).
- Quebrar leva tempo: segure o botão esquerdo, e as rachaduras mostram o quanto falta. Plantas saem na hora.
- Duas ferramentas, desenhadas na mão em primeira e em terceira pessoa. A **picareta** quebra pedra, minério e obsidiana 5 vezes mais rápido. A **glock** atira a até 40 blocos, com 4 de dano por tiro (a mão tira 2): blocos seguram a bala, água e plantas não. O pente tem 17 balas, contadas na barra, e recarrega sozinho quando esvazia. Com ela na mão não se quebra bloco.
- Vida de dez corações: os inimigos ferem, e cair também (até 3 blocos não dói; depois, 1 ponto por bloco; água amortece). Sem vida, aparece a tela de morte com a causa e o botão de renascer.
- Três plantas em planos cruzados na grama: papoula, margarida e capim.
- Folhas e plantas balançam com o vento, por um shader.
- Um catálogo de 30 itens (tecla C) para montar a barra de itens, com os blocos novos: minério de diamante, terracota, obsidiana, chapéu e caule de cogumelo, cerca (poste e travessas que se ligam aos blocos vizinhos; barra como um bloco e meio e não se pula), tocha, os seis do WePinky (grama, folha e areia rosa, pétalas, fita de cetim e pincel), os da fábrica (plástico rosa, dourado e cera de batom), as três plantas e as duas ferramentas.
- O bioma **WePinky**, uma paródia de marca de cosméticos: aparece onde o ruído de umidade é alto (e nunca perto do início), em manchas grandes, com grama e copas rosa, fitas de cetim penduradas, lagos rasos de perfume com pétalas boiando, pincéis de maquiagem nas margens e frascos e batons gigantes. Ao entrar, o céu e a neblina ficam rosados aos poucos e toca uma caixinha de música. O lago, como toda água, deixa quem anda nele na metade da velocidade.
- Tocha que emite luz: clique com o botão direito no topo de um bloco e ela fica em pé; na lateral, fica presa na parede, inclinada; no teto não cabe. A luz se espalha pelo ar até uns 14 blocos de distância e para em parede, sem atravessá-la. Zumbi não nasce onde a luz da tocha chega ao nível 8 (uns 6 blocos da tocha). Vidro e água não recebem a luz da tocha.
- Ciclo de dia e noite com céu em domo, sol, lua, neblina e iluminação com materiais.
- Três inimigos que surgem à noite, sorteados (zumbi 50 %, explosivo 25 %, arqueiro 25 %), nunca perto de tocha, e somem de dia. Zumbi: persegue e fere por contato; deixa carne.
- Explosivos (barris cinza com pavio) que surgem à noite: chegam perto, acendem o pavio e explodem em 1,5 s, abrindo um buraco no terreno e ferindo quem está perto; afastar-se além de 5 blocos apaga o pavio. Todos no raio levam dano (jogador, zumbis, arqueiros e outros explosivos) e são empurrados; água, obsidiana e o fundo do mundo resistem, e o buraco continua lá se o pedaço for regerado. Morto a golpes antes de explodir, não explode e deixa "Polvora".
- Arqueiros (esqueletos com arco) que ficam longe, recuam se você chega perto e atiram flechas em arco quando o veem; andar de lado desvia, a flecha cravada em bloco some depois de uns segundos, e ela só fere o jogador. Deixam "Osso".
- Batons gigantes (só no WePinky, de dia e de noite): ficam boiando no perfume com só os olhos amarelos de fora; se você chega a menos de 6 blocos estando na água ou a 2 da margem, dão o bote (5 de dano), saem atrás de você devagar e desistem em 2 s. Na fábrica, surgem no canal ao lado dos moedores, com bolhas antes do ataque. Cinco golpes ou três tiros derrubam e deixam "Cera de batom".
- Sons de quebrar, colocar, pular, recolher, atacar e levar dano, do tiro, da recarga, da picareta, da queda, do mergulho e da vitória, da explosão, do pavio, do arco e da flecha cravando, do bote e do golpe do batom, do moedor, do perfuminho salvo e a caixinha de música do WePinky (que cresce ao entrar no bioma e abaixa o ambiente de dia e de noite); passos conforme o material; fogo e água que soam da posição deles; ambiente de dia e de noite.
- Partículas: fragmentos de bloco, fumaça e faíscas da fogueira, respingos e poeira, bolhas debaixo d'água e confete na vitória.
- Menu principal, pausa com instruções, mira, barra de nove blocos, dez corações de vida e informações em tela.

## Conteúdos por aula

| Semana | Conteúdo | Onde aparece no código |
|---|---|---|
| 1 a 4 | Janela, laço principal, tempo de quadro; primitivas e cor por face; cubo 3D, profundidade, descarte de faces, instâncias; perspectiva e câmera com `gluLookAt` | `main.c`: `main`, `desenha`; `render/bloco.c`: `desenhaBloco`, `blocoEm`; `render/camera.c`: `aplicaProjecao`, `posicionaCamera` |
| 5 | Teclado por estado, mouse com yaw e pitch, colisão por caixa alinhada aos eixos, primeira e terceira pessoa | `sistemas/entrada.c`: `teclado`, `atualiza`, `movimentoMouse`; `entidades/jogador.c`: `posicaoLivre`, `moveJogador`, `desenhaJogador` |
| Texturas e transparência | Atlas em PPM, `GL_NEAREST`, alfa por cor-chave, recorte nas folhas, cerca desenhada como poste e travessas ligados aos vizinhos, mistura no vidro e na água com os semitransparentes ordenados, faces ocultas | `render/texturas.c`: `carregaAtlas`; `render/bloco.c`: `celulaDaFace`, `facesVisiveis`, `facesDaCerca`; `render/render.c`: `desenhaOpacos`, `desenhaTransparentes` |
| Iluminação e shaders | Ambiente, difusa e especular; materiais; Gouraud e plano; luz pontual e direcional; água e fogo em GLSL; vento nas folhas por shader de vértice, com a luz do pipeline fixo refeita no shader | `render/iluminacao.c`: `inicializaIluminacao`, `aplicaMaterial`, `desenhaDemonstracao`; `render/texturas.c`: `inicializaShaders`, `desenhaAgua`, `desenhaFogo`, `inicializaVento` |
| 8 | Dia e noite, domo celeste, sol e lua, neblina, billboards, plantas em planos cruzados | `render/ceu.c`: `atualizaCeuELuz`, `desenhaDomo`; `render/render.c`: `desenhaItem`, `desenhaPlanta` |
| 9 | Seleção por percurso em grade (com o raio contra as caixas da cerca), colisão da cerca no formato, quebrar e colocar, itens que caem, gravidade, pulo e queda, inimigos, tiro pelo mesmo raio da mira | `entidades/ferramentas.c`: `tempoDeQuebra`, `atira`; `mundo/mira.c`: `percursoEmGrade`, `atualizaQuebra`, `raioAcertaCerca` (raio contra as caixas da cerca), `quebraBloco`, `colocaBlocoMirado`; `entidades/itens.c`: `atualizaItens`; `entidades/inimigos.c`: `atualizaInimigos` |
| 10 | Interface 2D: menus como estados do jogo, botões com o mouse, mira, barra com miniaturas 3D (montada pelo catálogo da tecla C), corações | `interface/interface.c`: `iniciaInterface`, `desenhaInterface`, `desenhaBarraItens`, `desenhaCatalogo`, `desenhaCoracoes` |
| 11 | Áudio digital (miniaudio): sons de eventos com três variantes, passos por material, sons posicionais com atenuação pela distância, ouvinte na câmera; partículas em vetor fixo, desenhadas como billboards, na mesma fila ordenada do vidro e da fogueira | `sistemas/audio.c`: `s11_init`, `s11_update`, `tocarMaterial`; `sistemas/particulas.c`: `emitir`, `atualizaParticulas`; `sistemas/entrada.c`: `fonteDeAgua`; `render/render.c`: `desenhaBillboard`, `desenhaTransparentes` |
| 12 | Geração procedural: semente, função de espalhamento no lugar do `rand`, ruído de valor com oitavas, mapa de altura, vegetação, pedaços de 16 × 16 colunas gerados e descartados, alterações do jogador guardadas à parte, display lists por pedaço, construção determinística por região (a fábrica) | `mundo/geracao.c`: `espalha`, `ruidoValor`, `ruidoOitavas`, `alturaDoTerreno`; `mundo/mundo.c`: `geraPedaco`, `atualizaPedacos`, `cogumeloEm`; `mundo/fabrica.c`: `fabricaDaRegiao`, `constroiFabrica`; `mundo/alteracoes.c`: `registraAlteracao`, `reaplicaAlteracoes`; `render/render.c`: `gravaListas` |
| Luz por bloco | Nível de luz de cada bloco por inundação em largura numa grade (barrada por bloco opaco); cor por vértice com a média dos quatro blocos do canto e Gouraud; somada à luz do pipeline fixo como emissão, por `glColorMaterial` | `mundo/luz.c`: `inundaGrade`, `calculaLuzDoPedaco`, `mediaDoCanto`, `corDaLuz`; `render/iluminacao.c`: `ligaLuzDasTochas`; `mundo/tocha.c`: `apoioDaTocha` |

## Dependências

- Compilador C (`gcc` ou `clang`) e `make`
- OpenGL, GLU, freeglut e GLEW

É preciso usar a **freeglut**: a roda do mouse usa `glutMouseWheelFunc`, extensão dela (testado com a 3.4). Os shaders da água, do fogo e do vento precisam de OpenGL 2.0 ou mais; sem eles, o jogo avisa no terminal e desenha a água sem ondas e as folhas paradas. O áudio não precisa de nada instalado: a miniaudio já está no `miniaudio.h`.

**Ubuntu / Debian**
```bash
sudo apt install build-essential freeglut3-dev libglew-dev
```

**Arch / Manjaro**
```bash
sudo pacman -S gcc freeglut glew glu
```

**Windows**: MinGW com freeglut e GLEW. O `make` usa receitas de shell POSIX (`mkdir -p`, `rm -rf`, `for`): rode-o no shell MSYS2 MINGW64 ou no Git Bash, não no `cmd` nem no PowerShell.

**macOS**: usa a GLUT e o OpenGL do sistema. Essa GLUT não tem a roda do mouse, então a barra de itens é escolhida só pelas teclas 1 a 9.

## Como compilar e rodar

O `Makefile` reconhece a plataforma sozinho (macOS, Linux ou Windows com MinGW) e compila `src/*.c` e `src/*/*.c` com `-Wall -Wextra`, sem otimização:

```bash
make                      # gera build/mine (build/mine.exe no Windows)
./build/mine              # rode da pasta do projeto
make BUILD=/outra/pasta   # compila em outra pasta
make clean                # apaga a pasta de saída
```

Sem `make`, um comando só por plataforma (sem `-std=c99`, porque a miniaudio usa recursos de POSIX que o modo estrito esconde no Linux; o `make` compila só o jogo com `-std=c99`):

**Linux**
```bash
gcc src/*.c src/*/*.c -I src -I . -o mine -lGLEW -lGL -lGLU -lglut -lm -lpthread -ldl
./mine
```

**Windows (MinGW)**; o `windres` embute o ícone de `assets/minecraft.ico`:
```bash
windres mine.rc -O coff -o mine.res.o
gcc src/*.c src/*/*.c mine.res.o -I src -I . -o mine.exe -lglew32 -lfreeglut -lopengl32 -lglu32 -lwinmm -lole32 -luuid -lm
mine.exe
```

**macOS**
```bash
clang src/*.c src/*/*.c -I src -I . -o mine -framework OpenGL -framework GLUT -framework ApplicationServices -lpthread -lm
./mine
```

Rode o jogo **de dentro da pasta do projeto**: ele lê da pasta atual o `atlas.ppm`, o `sol.ppm`, o `lua.ppm`, as imagens do menu em `assets/ui/` e os sons em `sons/`.

- **Semente**: o primeiro argumento escolhe o mundo (`./mine 42`); sem ele, a semente é 35.
- **Sem áudio**: `make DEFS=-DS11_SEM_AUDIO BUILD=build/sem-audio` compila sem a miniaudio; as partículas continuam.
- **Terreno**: com `DEFS`, `-DFREQUENCIA=0.06`, `-DOITAVAS=1`, `-DRAIO_PEDACOS=3` mudam o relevo e quantos pedaços ficam em volta; `-DUSA_LISTAS=0` desliga as display lists, para comparar o FPS (sem listas a luz das tochas é refeita por bloco a cada quadro, então o FPS dessa variante cai mais perto de tochas).

## Controles

| Entrada | Ação |
|---|---|
| W / A / S / D | Andar (R, segurando, corre) |
| Espaço | Pular |
| Mouse ou ← / → | Olhar |
| Botão esquerdo | Segurar: quebrar o bloco sob a mira. Clique: atacar qualquer inimigo ou, com a glock na mão, atirar |
| Botão direito | Colocar o bloco escolhido na barra |
| Enter (nas telas de morte e vitória) | Renascer / continuar |
| 1 a 9 ou roda | Escolher o espaço da barra |
| C | Abrir / fechar o catálogo de blocos (clique num bloco para pô-lo no espaço escolhido; ESC também fecha) |
| + / - | Aproximar / afastar |
| Tab | Liberar / capturar o cursor |
| F5 ou V | Primeira / terceira pessoa (também no botão VISÃO do menu principal e da pausa) |
| P | Perspectiva / ortográfica |
| N / T | Pular para a noite ou o dia / ciclo rápido |
| O | Sol / lâmpada pontual |
| X | Atlas / texturas procedurais |
| I | Demonstração de iluminação (nela, 1 a 3 escolhem as componentes da luz, F / G o sombreamento e E a emissão) |
| K / H | Ir 4 pedaços à frente / voltar ao início |
| ESC | Pausa, ou voltar das instruções |
| Q (em um menu) | Sair |

## Como o mundo é montado

O mundo é dividido em **pedaços** de 16 × 16 colunas e 32 blocos de altura. Só os pedaços em volta do personagem existem na memória: ao andar, os que saem do raio são descartados e os que entram são gerados.

A altura de cada coluna vem de uma função determinística da posição e da semente: um **ruído de valor** com várias oitavas, que dá colinas e vales suaves. Onde a umidade (outro ruído, bem mais lento) passa de um limiar nasce o WePinky, que muda a grama, as plantas e as poças, com o início do mundo sempre fora dele. Abaixo do nível do mar entra água, e nas margens, areia; nos picos, neve. Árvores, árvores de cogumelo e flores são sorteadas pela mesma função de espalhamento (o cogumelo tem caule de 5 blocos e chapéu em guarda-chuva), e o minério de diamante nasce no lugar da pedra, em blocos isolados nos andares 1 a 4, também pelo espalhamento, por isso um pedaço descartado volta idêntico. O que o jogador quebra ou coloca fica guardado à parte e é reaplicado quando o pedaço é gerado de novo.

Todo acesso ao mundo passa por `blocoNoMundo` e `colocaBloco`, que convertem a posição para o pedaço certo. Cada pedaço é desenhado por display lists, regravadas só quando ele muda.

Os blocos usam o atlas `atlas.ppm`: 128 × 128 pixels (8 × 8 células de 16 × 16). As células 0 a 10 vêm de `tools/atlas/atlas-original-64.ppm`; as novas são desenhadas por `tools/atlas/gera-atlas.py`. Para regerar o atlas, rode `python3 tools/atlas/gera-atlas.py` e confira com `python3 tools/atlas/testa-atlas.py` (da raiz). Editar uma textura antiga é editar o `atlas-original-64.ppm` e regerar: editar o `atlas.ppm` à mão se perde na próxima geração. O magenta vira transparente (folhas), e o vidro e a água ficam semitransparentes. O leitor de PPM não aceita comentários no cabeçalho.

## Demonstrações de erros (semanas 10 e 12)

Cada defeito mostrado em aula é uma macro de compilação; sem nenhuma, o jogo é o correto. Compile com a macro em `DEFS`, numa pasta de saída própria (cada combinação de macros precisa de objetos próprios), e rode da pasta do projeto:

```bash
make DEFS="-DDEMO_PCG_RAND=1" BUILD=build/espetos
./build/espetos/mine
```

`make variantes` compila de uma vez todas as macros desta tabela, mais `-DS11_SEM_AUDIO`, `-DUSA_LISTAS=0` e `-DRAIO_PEDACOS=3`, exigindo zero aviso.

| Macro | O que mostra |
|---|---|
| `DEMO_UI_MATRIX_ONLY` | Só a projeção guardada: a mira acompanha a câmera |
| `DEMO_UI_FIXED_BAR` | Barra em posição fixa: sai do centro ao redimensionar |
| `DEMO_UI_RAW_MOUSE_Y` | Mouse sem inverter a altura: clique e destaque espelhados |
| `DEMO_UI_PAUSE_CLOCK` | Pausa sem reiniciar o relógio: o personagem avança de uma vez ao voltar |
| `DEMO_PCG_RAND` | Alturas com `rand()`: espetos, e o terreno muda ao voltar |
| `DEMO_PCG_LOCAL` | Ruído com a posição dentro do pedaço: o mesmo pedaço repetido |
| `DEMO_PCG_TRUNCA` | Divisão que trunca rumo a zero: faixa duplicada perto da origem |

## Sons

Os 99 sons em `sons/` (WAV mono, 44,1 kHz): 72 vieram do PR da semana 11, 10 são das ferramentas, da queda e do objetivo (`tiro`, `tiro_2`, `tiro_3`, `recarga`, `picareta`, `picareta_2`, `picareta_3`, `queda`, `mergulho`, `vitoria`), 10 são do explosivo e do arqueiro (`explosao`, `explosao_2`, `explosao_3`, `pavio`, `arco`, `arco_2`, `arco_3`, `flecha_crava`, `flecha_crava_2`, `flecha_crava_3`) e 7 são do WePinky (`wepinky`, laço de 8 s de caixinha de música; `moedor`, vidro triturado; `perfuminho`, piados contentes; `batom_bote` e `batom_bote_2`, sibilo com respingo; `batom_golpe` e `batom_golpe_2`, estalo seco). Estes vinte e sete são gerados por `tools/sons/gera-sons.py` (só biblioteca padrão do Python, semente fixa: rodar de novo dá os mesmos arquivos), sem direitos de terceiros; para regerar, rode `python3 tools/sons/gera-sons.py` da raiz. Dos 72, a maior parte foi sintetizada pelo grupo e oito foram adaptados de terceiros e continuam com os direitos dos seus titulares: fogo, quebrar madeira, colocar bloco, pular, atingir e coletar, a partir de vídeos do YouTube; o dano ("Steve OOF", do Minecraft) e a morte ("Mario falling"), a partir de arquivos fornecidos pelo grupo.
