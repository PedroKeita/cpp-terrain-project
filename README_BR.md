# cpp-terrain-project

[![CI](https://github.com/PedroKeita/cpp-terrain-project/actions/workflows/ci.yml/badge.svg)](https://github.com/PedroKeita/cpp-terrain-project/actions/workflows/ci.yml)
[![Licença: MIT](https://img.shields.io/badge/licen%C3%A7a-MIT-blue)](LICENSE)
![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C)

Read in English: [README.md](README.md)

## 1. O que é

Uma ferramenta desktop para prototipar terrenos de jogos e de RPG de mesa em segundos. Você desenha o mapa em 2D com
pincéis que têm significado (cumeeira, vale ou rio, platô, água) e ele vira um terreno 3D que dá para orbitar,
percorrer a pé e exportar para Unity, Unreal ou Blender. Sobre o terreno há um sandbox físico: despeje areia, água,
lava ou gelo, comece um incêndio, ligue o vento e veja como o mapa se comporta antes de usá-lo.

O problema: montar uma paisagem convincente numa engine ou num modelador leva horas de escultura. Aqui um esboço
grosseiro já dá montanhas com erosão, rios e lagos, e o mesmo esboço com outra semente dá uma variação.

Começou como trabalho da faculdade (computação gráfica) em 2025 e eu continuei desenvolvendo.

## 2. Demonstração

[![Um esboço virando terreno 3D, lava encontrando água e a caminhada em primeira pessoa](images/demo.gif)](images/terrain-sketch.mp4)

[Veja o vídeo completo](images/terrain-sketch.mp4) (40 segundos, com som).

![Esboço 2D](images/before-convert.png)
![Terreno 3D](images/after-convert.png)

Baixe a versão para Windows (não precisa instalar) no
[último release](https://github.com/PedroKeita/cpp-terrain-project/releases/latest).

## 3. Stack e por quê

| Tecnologia | Por quê |
|---|---|
| **C++17** | As partes pesadas são laços numéricos sobre grades grandes (solver, erosão, simulação a 30 Hz); precisam de velocidade nativa e controle de memória. |
| **Eigen** | Álgebra linear esparsa para o solver de Poisson e arrays densos para todas as grades. Só headers, então o núcleo compila sem mais nada ([ADR-0001](docs/decisions/0001-core-library-with-eigen-only.md)). |
| **Qt 5.15 / 6 Widgets** | Interface desktop multiplataforma, com área de desenho e um widget OpenGL embutido. |
| **OpenGL 3.3 + GLSL** | Vista 3D ao vivo na mesma janela, com shaders meus para terreno, água, lava e fogo ([ADR-0004](docs/decisions/0004-own-opengl-viewport.md)). |
| **CMake + presets** | Uma descrição de build para Linux, Windows e CI; `cmake --workflow --preset core` compila e testa com um comando. |
| **GoogleTest** | Testes unitários e de integração do núcleo, sem interface gráfica. |
| **clang-format / clang-tidy** | Formatação e análise estática que acha bugs, em versões fixas para todas as máquinas concordarem. |
| **Docker, GitHub Actions** | O mesmo build em qualquer lugar; o CI roda lint, testes com GCC e MSVC, sanitizers, um mínimo de cobertura e publica os releases. |

## 4. Arquitetura

```mermaid
flowchart LR
    subgraph app["App desktop: Qt + OpenGL"]
        paint["Área de esboço"] --> window["MainWindow"]
        window --> view["Vista 3D"]
    end
    subgraph core["terrain_core: só Eigen, sem Qt"]
        gen["geração: Poisson, ruído, erosão"]
        sim["thread da simulação: materiais, calor, vento"]
        out["exportação: PNG / RAW / PGM / OBJ"]
    end
    window -- "thread de trabalho" --> gen -- "heightmap" --> window
    window -- "comandos" --> sim -- "snapshots" --> window
    window --> out
```

Duas camadas: todo algoritmo fica no `terrain_core`, uma biblioteca que não conhece o Qt e é toda testada; a app só
desenha, repassa a entrada do usuário e mostra resultados. O sandbox roda numa thread própria: a interface envia
comandos e lê snapshots imutáveis, então só uma thread escreve no mundo. Detalhes, fluxo de dados e threads:
[docs/architecture.md](docs/architecture.md).

## 5. Como rodar

Pré-requisitos: CMake 3.25+, Ninja, um compilador C++17 (GCC, Clang, MSVC ou MinGW) e Qt 5.15+ ou 6 para a app.
O CMake baixa o Eigen e o GoogleTest. Não há configuração nem segredo para definir, por isso não existe arquivo `.env`.

```bash
git clone https://github.com/PedroKeita/cpp-terrain-project.git
cd cpp-terrain-project
make run              # compila a app com o preset "app" e abre
```

Sem `make`: `cmake --preset app && cmake --build --preset app`, depois rode `out/app/cpp-terrain-project`.
No Windows, o `make` é o `mingw32-make` do MinGW do Qt, rodado pelo Git Bash.

**Controles**

| Onde | Entrada | Ação |
|---|---|---|
| Esboço | `1`-`8`, arrastar com o botão esquerdo | Escolher um pincel (cumeeira, vale, platô, água, borracha, flores, ovelhas, cervos) e pintar |
| Esboço | `[` `]`, `G`, `N`, `Ctrl+Z` | Tamanho do pincel, gerar, nova semente, desfazer |
| Vista 3D | Arrastar com o botão esquerdo / direito, roda, duplo clique | Orbitar, mover, zoom, resetar |
| Vista 3D | `T` | Modo escultura: elevar, rebaixar, suavizar, nivelar, ou despejar materiais da paleta |
| Vista 3D | `P` | Rodar / pausar a simulação de materiais |
| Vista 3D | `F`, depois `WASD`, `Espaço`, `Shift`, `Esc` | Andar pelo terreno em primeira pessoa |
| Barra | Exportar | PNG 16 bits (Unreal), RAW (Unity), PGM ou uma malha OBJ |

## 6. Como rodar os testes

```bash
make test             # núcleo + 154 testes, sem precisar do Qt
make lint             # checagem do clang-format + clang-tidy (pip install -r requirements-dev.txt)
make docker-test      # o mesmo no Docker, sem instalar nada além do Docker
make docker-coverage  # relatório de cobertura em out/coverage-report, falha abaixo de 80%
```

Há testes unitários por módulo (`tests/<domínio>/`) e testes de integração (`tests/integration/`) que vão de um
esboço até um arquivo no disco e o leem de volta, e que despejam água num terreno gerado para conferir que ela chega
ao lago desenhado. A cobertura de linhas do núcleo fica entre 97% e 98%.

## 7. Decisões técnicas e trade-offs

Cada uma tem um registro curto com o contexto, as alternativas rejeitadas e o custo, em
[docs/decisions/](docs/decisions/README.md). As principais:

- Núcleo sem interface gráfica, só com Eigen: os testes rodam em qualquer lugar, ao custo de eu escrever pequenos filtros de imagem.
- Interpolação por screened Poisson para os traços: sempre tem solução e gera encostas naturais, mas os picos precisam de um passo de afinamento.
- Erosão por gotas na CPU, limitada a uma grade de 512: determinística e testável, com detalhe fino limitado em mapas enormes.
- Solver cascádico acima de 320x320: 1,9 s em vez de 7,5 s em 1025x1025, com um pequeno erro de aproximação.
- Sandbox em camadas de altura, não em voxels: cerca de 18 ms por passo para o mapa inteiro, mas sem cavernas nem saliências.

## 8. Como usei IA

Usei um assistente de programação com IA (Claude Code) neste projeto depois da versão da faculdade, e quero deixar
claro quem fez o quê.

**O que eu escrevi:** os cálculos e algoritmos de geração do terreno (o sistema de restrições, o ruído, o pipeline
como um todo) são meus. A IA propôs duas otimizações nessa parte, a erosão por gotas e o solver cascádico, e eu
aceitei depois das medições do [ADR-0003](docs/decisions/0003-droplet-erosion-on-a-capped-grid.md) e do
[ADR-0005](docs/decisions/0005-cascadic-solver-for-large-maps.md).

**O que eu deleguei:** o sandbox de materiais (areia, água, lava, fogo, vento, reações e a thread) foi escrito pela
IA a partir dos meus pedidos: pedi algo no espírito dos jogos de areia caindo, mas sobre o terreno 3D, e aprovei o
desenho. Também deleguei a refatoração que tirou a lógica da janela para o núcleo testado, a suíte de testes, o build
e o CI (presets, Docker, Makefile, GitHub Actions, releases) e a maior parte da documentação.

**Como eu revisava:** a IA trabalhava em etapas pequenas e parava para a minha aprovação no fim de cada uma. Eu lia
os diffs, rodava a app para ver se o comportamento fazia sentido, e exigia teste antes do código e o CI verde.

**Onde a IA errou e como foi corrigido:**

- **Lava que não se mexia.** O amortecimento do fluxo era aplicado por subpasso, e não por segundo, então a lava
  parava quase na hora. Vi isso na app; passou a ser amortecimento por segundo, que se comporta igual com qualquer
  tamanho de passo.
- **A água deixava uma película no mapa inteiro.** O modelo de fluidos nunca deixava uma camada fina chegar a zero.
  Corrigido deixando a água muito rasa ser absorvida pelo solo, e o teste passou a conferir que a água escorre morro
  abaixo.
- **Checagens verdes que não checavam nada.** O clang-tidy acusava zero avisos porque não achava os headers do MinGW
  e falhava em silêncio; depois, a checagem de formatação passava porque recebia uma lista vazia de arquivos. Os dois
  casos foram pegos quebrando o código de propósito e vendo que a checagem continuava passando. Agora ela recusa
  lista vazia.
- **Um crash sem mensagem.** Uma exceção lançada dentro da thread da simulação encerrava a app inteira. Achado ao
  revisar o tratamento de erros; agora cada comando roda protegido, e as falhas são contadas e mostradas na barra de
  status.

O que eu tiro disso: o que a IA entrega, inclusive a verificação que ela mesma faz, precisa ser verificado. Um teste
que nunca falhou não prova nada, então nas checagens importantes eu garanto que elas falham quando o código quebra.

## 9. Limitações conhecidas e próximos passos

**Limitações**

- O fogo se espalha rápido demais: a maior parte de uma floresta queima em cerca de 12 segundos.
- Os materiais não entram no desfazer e não são exportados com o terreno.
- Gerar o esboço de novo apaga a rocha formada por lava resfriada.
- O modelo de camadas de altura não representa cavernas nem saliências.
- A malha 3D é refeita a cada quadro da simulação; tudo bem em 384x384, desperdício acima disso.
- O release é só para Windows; no Linux e no macOS é preciso compilar.

**Próximos passos**

- Mais sandbox: chuva, erosão e lama; neve e avalanches; dunas movidas pelo vento; petróleo e água salgada; clima.
- Salvar e abrir uma cena inteira (esboço, escultura e materiais).
- Atualizar só as partes da malha que mudaram em cada quadro.
- Um AppImage para Linux no workflow de release.

## Licença

[MIT](LICENSE)
