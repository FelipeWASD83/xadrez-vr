# CLAUDE.md: xadrez-vr

Xadrez contra o Stockfish em VR no PC (criado em 01/12/2026). **Unreal Engine 5.8 em C++, Vulkan,
OpenXR.** Feito para Quest pelo Virtual Desktop (runtime VDXR) ou pelo Link. Código em inglês, texto da tela
em português e inglês (`ChessVR::Tr`, pelo idioma do Windows; `-lang=en` força).
Versão em `Config/DefaultGame.ini` (`ProjectVersion`) e no topo do `CHANGELOG.md`.

## Por que essa stack

- Jogo nativo, com Vulkan de preferência. Unreal porque o VR (OpenXR,
  estéreo, controles) vem pronto e o render da sala e das peças fica bem melhor que um motor próprio
  em Python+GL.
- Vulkan passa pelo VDXR: o runtime do Virtual Desktop tem interop Vulkan (`vulkan_interop.cpp` no
  código do runtime). Se algum dia o VR não subir em Vulkan, `play.bat dx12` abre em DirectX 12.
- **Stockfish 19 do winget** como adversário, por UCI num processo
  filho (`StockfishEngine`), em prioridade abaixo do normal para não roubar quadro do VR.
- **Regras próprias em C++ puro** (`Source/ChessVR/Private/Chess/ChessRules.*`): a Unreal precisa
  saber os lances legais para marcar casas e validar o que o jogador faz. O mesmo arquivo compila
  fora da Unreal no `Tools/test-rules.ps1` (perft nas seis posições de referência, todas batendo).
- Peças: FBX exportados do Blender em `Assets/Pieces`. Trocou um FBX? Apagar
  `Content/ChessVR/Pieces` antes do `prepare.ps1`.

## Como roda

- `prepare.ps1`: gera texturas e sons (`Tools/make_assets.py`, numpy + Pillow, saída em
  `Assets/Generated`, fora do git), compila (`Build.bat ChessVREditor`) e roda o
  `Tools/create_content.py` no editor (commandlet `pythonscript`): importa peças, texturas e sons e
  cria os materiais `M_Surface`, `M_Glow`, `M_Overlay` e o mapa vazio. `Content/` é todo gerado e
  fica fora do git; para refazer um asset, apagar o `.uasset` e rodar de novo.
- `play.bat`: `UnrealEditor.exe ChessVR.uproject -game -vr -vulkan`. Sem `.exe` empacotado.
- A sala, o tabuleiro, o painel e as luzes são montados em C++ quando o jogo começa
  (`AChessGameMode::StartPlay`); o mapa é um mundo vazio.

## Código (`Source/ChessVR`)

- `ChessGameMode`: monta tudo e roda as cenas de teste (`-ChessTest=`).
- `ChessBoard`: o jogo. Estado, lances (aplica e anima), destaques das casas, peças capturadas,
  conversa com o Stockfish e o texto do painel. Coordenadas: centro do tabuleiro na origem do ator
  (tampo da mesa); fileiras em +Y, brancas sentam em -Y. **Na Unreal (eixos de mão esquerda) quem
  olha para +Y tem a direita em -X**, por isso a coluna a fica em +X (`FileX`). Trocar isso espelha
  o tabuleiro.
- `ChessPiece`: uma peça (malha + cápsula de colisão para o laser), animação em arco.
- `ChessPanel`: painel em pé na mesa, à esquerda do jogador; texto por `UTextRenderComponent`,
  até quatro botões.
- `ChessPlayer`: o jogador. VR: dois controles (pose `Left/Right` para a mão, `LeftAim/RightAim`
  para o laser), gatilho e grip lidos direto das teclas `OculusTouch_*`. Sem óculos, o mesmo laser
  sai do mouse. O recentralizar é próprio (gira e move a origem do tracking até a cabeça ficar na
  cadeira), não o `ResetOrientationAndPosition`.
- `ChessRoom`: sala, mesa, cadeira do adversário (troca de lado com a cor), janela, luminária,
  exposição fixa.
- `StockfishEngine`: acha o executável (PATH, `WinGet\Links`, `WinGet\Packages\Stockfish*`,
  `-stockfish=<caminho>`), fala UCI por pipe numa thread, um pedido por vez. Níveis em `Levels`
  (Skill Level 0 no Iniciante, `UCI_Elo` de 1400 a 2800, força total no Invencível).

## Armadilhas

- **Input do OpenXR:** com nenhum Input Mapping Context nas configurações do Enhanced Input, o
  plugin OpenXR da 5.8 cria uma ação para cada tecla XR (`BuildLegacyActions`) e as teclas
  `OculusTouch_*` chegam ao `PlayerController`. Se alguém puser um mapping context padrão nas
  configurações, isso para e os controles morrem.
- O laser ignora a sala (sem colisão); só peças, a caixa do tabuleiro e os botões do painel
  bloqueiam `ECC_Visibility`. Peça segurada ou capturada perde a colisão.
- Arrasto pelo laser segue o deslocamento do ponteiro no plano do tabuleiro desde o clique, não o
  ponto onde o laser bate: mirando o topo de uma peça alta o ponto no plano cai duas casas atrás.
- Cena de teste não grava cor nem nível (`SaveSettings` sai cedo com `-ChessTest=`).
- **`FString::StartsWith("")` é falso na Unreal.** O `WaitFor` do motor trata prefixo vazio como
  "qualquer linha" à mão; sem isso o laço do `uci` engolia todas as respostas e parecia que o pipe
  não funcionava (custou uma tarde em 01/12/2026: o pipe sempre funcionou).
- O Stockfish sobe por `CreateProcessW` direto, com lista explícita de handles herdados e prioridade
  abaixo do normal. As pontas do filho ficam abertas até fechar o motor, como no `ExecProcess` da Unreal.
- **Exposição fixa em -5** (`ChessVR::ExposureBias`, `-exposure=<valor>` para calibrar). Tudo que é
  emissivo (`MakeGlow`, brilho de peça) é multiplicado por 2^5 em `EmissiveScale`; sem isso
  botões, pontos e marcas de casa saem pretos. As marcas translúcidas têm força 1,7: debaixo da
  luminária o tabuleiro passa de 1,0 em HDR e uma cor fraca a meia opacidade some.
- A luminária fica sobre o centro do tabuleiro, então a frente das peças ficava na sombra: duas
  luzes suaves sobre as cadeiras (`ChessRoom`) iluminam pela frente. Não tirar.
- Idioma pelo `FPlatformMisc::GetDefaultLanguage()` (o do Windows); a cultura da Unreal cai em
  inglês sem dados de localização.
- O `\x` de `\xadrez-vr` no `-script=` do editor vira escape hexadecimal: o `prepare.ps1` passa o
  caminho com barra normal.
- Teste que trava deixa a `UnrealEditor-ChessVR.dll` presa e o link falha (LNK1104). Matar só o
  processo do teste (conferir a linha de comando); se o Windows não soltar, renomear a DLL presa
  (`*.locked-*` em `Binaries`, fora do git) e compilar de novo.
- **VR nunca foi testado por agente** (sem óculos aqui): os testes rodam com `-nohmd`.

## Testes

- Regras: `Tools\test-rules.ps1`.
- Cenas escondidas (`-RenderOffscreen -nohmd`): `Tools\test.ps1 [-Scenes ...] [-Resolution 3440x1440]`.
  `board`, `select` (e2 selecionado, mira em e4), `promo` (bxa8 com escolha de cavalo),
  `black` (partida de pretas, Stockfish abre), `game` (Stockfish contra si mesmo até 30 lances),
  `fps` (15 s de partida automática, grava `fps.txt`). Fotos em `Saved\ChessTest\<resolução>\`.
- Compilar só o C++: `Tools\build.ps1`.
- **Só escondido, nunca janela.**

## Fps

Medido em 01/12/2026, escondido, 3440x1440, Vulkan, GPU livre, com o Stockfish jogando contra si
mesmo em 12 threads: **510 fps de mediana**, 393 nos 5% piores, 1,7 ms de GPU. No Quest 3 são uns
1,9 vez esses pixels em dois olhos com MSAA 4x; folga grande para 72 a 120 Hz, mas **o número no
óculos não foi medido** (sem óculos aqui).

## Atualização

Sem atualizador: não há `.exe` empacotado nem release, o jogo abre pelo editor (`play.bat`).
