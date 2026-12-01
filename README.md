# Xadrez VR

Xadrez contra o Stockfish em realidade virtual, no PC (PC VR por OpenXR). Você senta numa sala
à noite, com uma mesa, um tabuleiro de madeira e peças modeladas no Blender, e joga
com os controles do Quest. Sem óculos, o jogo abre no monitor e se joga com o mouse.

## Como abrir

1. Uma vez (e de novo depois de mexer no C++): `prepare.ps1`
   (`powershell -ExecutionPolicy Bypass -File .\prepare.ps1`). Gera texturas e sons, compila e
   importa as peças. Precisa da Unreal 5.8 em `C:\Program Files\Epic Games\UE_5.8` e do
   Stockfish (`winget install Stockfish.Stockfish`).
2. Conecte o Quest pelo Virtual Desktop (ou pelo Link) e rode `play.bat`.
   Na primeira vez a Unreal compila os shaders de Vulkan: pode demorar alguns minutos.
3. Se o VR não abrir em Vulkan, `play.bat dx12` abre em DirectX 12.

## Controles

| VR (Touch) | O que faz |
| --- | --- |
| Gatilho, apontando | Seleciona uma peça sua; aponte uma casa marcada e aperte de novo para mover. Também aperta os botões do painel. |
| Gatilho segurado | Arrasta a peça pelo laser e solta na casa. |
| Grip perto de uma peça | Pega a peça com a mão; solte em cima da casa. |
| B ou Y | Recentraliza (põe sua cabeça no lugar da cadeira, olhando o tabuleiro). |
| Analógico direito, cima e baixo | Sobe ou desce a mesa. |

Sem óculos: clique na peça e depois na casa, ou arraste. Esc sai.

As casas possíveis aparecem com um ponto verde (ou vermelhas, se for captura); o último lance
fica em âmbar e o rei em xeque em vermelho. Na promoção, o painel mostra Dama, Torre, Bispo e Cavalo.

## Painel

Fica em pé na mesa, à sua esquerda: de quem é a vez, os últimos lances, nova partida de brancas ou
de pretas e o nível. O nível troca a cada toque: Iniciante, Fácil (1400), Médio (1800),
Difícil (2300), Mestre (2800) e Invencível (o Stockfish inteiro). Cor e nível ficam salvos.

## Testes (sem abrir janela)

- Regras: `powershell -ExecutionPolicy Bypass -File .\Tools\test-rules.ps1` (perft nas seis
  posições de referência, SAN, finais de partida).
- Cenas com foto: `powershell -ExecutionPolicy Bypass -File .\Tools\test.ps1` (tabuleiro, seleção,
  promoção, partida de pretas, partida automática e fps), fotos em `Saved\ChessTest\<resolução>\`.
