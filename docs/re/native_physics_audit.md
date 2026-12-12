# Comparação da física do SDL com o Dreamcast

O `vf3port --physics-trace` registra o estado inicial e uma linha por
lutador após cada tick de simulação. O mesmo caminho do jogo roda a
movimentação, testa a geometria de contato e avança a pose. O CSV inclui
origem consolidada no mundo, posição efetiva usada pelo desenho e pelas
cápsulas, altura da pose, vida, orientação,
defesa, ação, contato, bloqueio, animação e resultado da rodada.
`--physics-input` fornece uma máscara hexadecimal de `src/native/fight.h`
por tick e substitui a entrada do jogador. O oponente continua sob a CPU.

O exportador lê os dois atores apontados pelos slots em RAM dos savestates
do Flycast. Usa a origem em `actor + 0x10`, a vida de 16 bits em `+0x46`
(confirmada pela escrita em `0x8C0BF830`), os seletores em `+0x60` e `+0x61`
e o bit `0x400` em `0x0C29BCCC` para ring-out. A vida usa escalas diferentes
nas duas versões. A comparação mede o tick em que ela diminui.

O relatório compara X/Y/Z, deslocamento por tick, perda de vida e ring-out.
Para cada campo, informa o primeiro desvio, o maior erro e o número de
amostras. Por padrão, as origens são comparadas como float32 com tolerância
zero. O teste exige ticks consecutivos, os mesmos controles, a mesma arena,
os mesmos seletores de lutador, posições iniciais iguais e evidência de uma
partida controlável contra CPU no original. Uma captura do modo demonstração
é identificada mesmo quando foi produzida com um roteiro de botões.
Para exigir cobertura de um evento, passe `--require-event health_loss`
ou `--require-event ring_out`. O relatório inclui o primeiro tick de cada
evento observado em cada versão. Sem um evento exigido no Dreamcast,
o caso recebe `INCOMPARABLE`.

| Código de saída | Resultado |
|---:|---|
| 0 | As medições deste caso coincidiram |
| 1 | Houve divergência em um caso comparável |
| 2 | O caso tem diferenças de cenário, controle, posições iniciais ou cobertura |
| 3 | Falha de leitura ou formato |

Tipo de contato, defesa, hitstop, suporte no chão, penetração, início do
juggle e aterrissagem ainda precisam de campos equivalentes do original.
O rastro do SDL mostra ação e altura de pose para investigar esses casos.
Uma comparação da trajetória requer uma captura controlável para cada caso
de avanço, recuo, esquiva, golpe no vazio, acerto, defesa, lançamento,
golpe aéreo, aterrissagem e saída de ringue. Um par de rastros sem nenhum
evento de dano ou ring-out fornece zero exemplos desses eventos.

## Exemplo reproduzível

Estado 5 contém Akira/Wolf em ST0C durante a demonstração. A captura
exporta 24 amostras com o estado inicial. O relatório marcou
`INCOMPARABLE` por modo e origem inicial. No tick zero, Akira está em
`(-1.0000, 8.3360, 0.0000)` no SDL e
`(0.1193, 8.9900, -3.2263)` no Dreamcast.

```powershell
$out = 'extract/analysis/native_physics_audit_demo'
python tools/native_motion_timeline_probe.py `
    --state extract/analysis/st01_oracle_view_v1/data/vf3_5.state `
    --frames 13 --checkpoint 1 --image extract/exe/1ST_READ.unsc.bin `
    --actor 0x0c1fefe4 --actor 0x0c20138c --out $out
python tools/physics_audit.py retail "$out/motion_timeline.json" build/physics-original.csv `
    --native-input build/physics-neutral.txt
$env:SDL_VIDEODRIVER = 'dummy'
$env:SDL_AUDIODRIVER = 'dummy'
.\build\vf3port.exe build/vf3_assets.vfa --stage ST0C --frames 11 `
    --physics-input build/physics-neutral.txt --physics-trace build/physics-sdl.csv
python tools/physics_audit.py compare build/physics-sdl.csv build/physics-original.csv
```

Para um caso controlável, use o savestate correspondente e passe o roteiro
`KEYF` em `--play`. Use `--control-evidence` no exportador para registrar
a evidência de controle, `--key BIT_DC:MÁSCARA_SDL` para cada botão usado
e `--input-lag` para informar o deslocamento medido entre o `KEYF` e o
tick observado. O comparador verifica as máscaras realmente usadas pelo SDL.
O exportador de savestates ainda não prova a correspondência dos checkpoints
com o contador de quadros do jogo. Para uma verificação estrita, use o modo
Arcade abaixo.

## Rodada Arcade com controle comprovado

O [hook de Maple no Flycast](patches/reference_frame_dump.md) aplica a entrada
na própria resposta de port A. O Start do poll 600 tirou o original do
estado de demonstração 3. A sequência passou por 22, 23, 4, 5 e 6 até a
rodada em ST0C. O primeiro poll ativo do estado 7, subestado 9, foi 1822.
Na repetição com o direcional para a direita, Akira recebeu o primeiro
comando no poll 1835 e entrou na animação `0x6f1` no poll 1837. Na
repetição neutra continuou em `0x41a`. O X de Akira passou de −1,0000 para
−0,3176 até o poll 1869.

Os polls 1822 a 1869 corresponderam exatamente aos quadros 1133 a 1180
nos dois replays do Dreamcast. O hook lê `0x0c1fd7c8`, incrementado por
`0x8c0c2b80` após as chamadas de atualização da cena. Se houver saltos ou
repetições nesse contador, o exportador mantém a amostra como poll Maple.

O comparador cruzou 96 amostras com o SDL. Ao subtrair a repetição neutra
da repetição com direita em cada versão, o primeiro deslocamento X de
Akira apareceu no tick 14 no SDL (+0,093600) e no tick 35 no Dreamcast
(+0,682396) na versão que usava velocidade fixa. O rastro retail mostra a
troca de animação no tick 15, antes da mudança de X. A maior diferença de
resposta em X daquela versão foi 1,310403 unidades nesta janela.

O relatório completo mantém `INCOMPARABLE`. O oponente original usa o
seletor 17 e o SDL usa 20. O boot interpretado do mesmo Arcade mostra a
origem de Akira em X = −1 e Z = 0. O original grava primeiro o Y da malha
em `0x0c0c7ea0` (8,336000, os mesmos bits do SDL). Em seguida
`0x0c074816` soma o ajuste guardado em `actor + 0x13ac` e grava 8,320752.
O cálculo de apoio em `0x0c0c6770` preenche esse ajuste antes da chamada.
O SDL usa a primeira altura em `vf3_stage_fighter_position`. A diferença
medida depois do ajuste é de −0,015248.

```powershell
$ref = 'tools/emu/flycast-ref-build/flycast.exe'
$menu = 'tools/vf3_arcade_menu_polls.txt'
$neutral = 'extract/analysis/physics_arcade_frame_neutral'
$pulse = 'extract/analysis/physics_arcade_right_only_v2'
Get-Content $menu | Set-Content build/physics-arcade-pad.txt -Encoding ascii
Add-Content build/physics-arcade-pad.txt '1835 1855 80' -Encoding ascii
python tools/flycast_capture.py --emulator $ref --hle-bios --arcade-trace `
    --arcade-pad $menu --out $neutral --timeout 64
python tools/flycast_capture.py --emulator $ref --hle-bios --arcade-trace `
    --arcade-pad build/physics-arcade-pad.txt --out $pulse --timeout 64
python tools/physics_audit.py arcade-check "$pulse/arcade_polls.csv" "$neutral/arcade_polls.csv" `
    build/physics-arcade-check --ticks 47 --key 0x80:0x2
python tools/physics_audit.py arcade-check "$pulse/arcade_polls.csv" "$neutral/arcade_polls.csv" `
    build/physics-arcade-damage --ticks 150 --key 0x80:0x2 --require-event health_loss
```

`arcade-check` acha o primeiro poll da rodada ativa, verifica o contador
retail, roda o executável SDL com e sem o comando e grava os quatro CSVs,
as máscaras e `report.json`. Use `--start` para especificar outro início.
O caso de 150 ticks cobre os quadros 1133 a 1283 do original. A primeira
perda de vida de Akira ocorreu no tick 41 do SDL e no tick 91 do Dreamcast.
Esse trecho contém dois eventos de perda de vida no SDL e um no Dreamcast.
O resultado permanece `INCOMPARABLE` pelas diferenças de oponente e de
origem inicial. Os tempos registram o que ocorreu em cada luta.

Os índices do roteiro são do boot com REIOS, sem savestate. O exportador
confere os dois lutadores e as origens observadas antes da entrada, rejeita
polls fora da rodada e exige uma resposta do jogador que difira da repetição
neutra. A linha registra o estado antes de o guest receber o pacote daquele
poll. Por isso o rastro exportado atribui a cada amostra o pacote anterior.

Para rastrear as escritas nas coordenadas de Akira, rode a sequência de
Arcade em modo interpretado. O modo interpretado chegou à rodada ativa em
outro poll e repetiu o contador de quadros em vários polls. O intervalo
abaixo envia a direita dentro da rodada e usa o CSV e o log da mesma
execução. O subcomando `root-writes` procura uma sequência única de
escritas que liga os dois valores observados. Ele converte o PC pós-leitura
do log para o endereço da instrução.

```powershell
$roots = 'extract/analysis/physics_arcade_right_root_v1'
Get-Content $menu | Set-Content build/physics-right-interpreter.txt -Encoding ascii
Add-Content build/physics-right-interpreter.txt '2228 2248 80' -Encoding ascii
python tools/flycast_capture.py --emulator $ref --hle-bios --arcade-trace `
    --arcade-pad build/physics-right-interpreter.txt --reference-write-range 0x0c1feff4 12 `
    --out $roots --timeout 88
python tools/physics_audit.py root-writes "$roots/arcade_polls.csv" "$roots/run.log" `
    --press 2228 --end 2260 --actor-address 0x0c1fefe4
python tools/sh4_linear.py 0x0c0af784 0x0c0af7b6
.\build\vf3af734.exe
```

Akira entrou em `0x6f1` no poll 2231 e voltou a `0x41a` no poll 2251.
Entre os polls 2250 e 2251, o X saiu de −1. A instrução `0x0c0ad284`
gravou −0,927390 e `0x0c0af7b0` gravou −0,962972, o valor observado no poll
2251. A segunda escrita subtrai de `actor + 0x430` o X do deslocamento
rotacionado a partir de `actor + 0x1d04` e `+0x1d0c`. O código dessa rotina
já existe em `src/fight/af734.c`. Os valores desta execução interpretada
correspondem à duração do pulso em quadros daquela execução e não podem ser
comparados diretamente aos valores do dinarec pelo número do poll.

O SDL agora usa a diferença entre amostras consecutivas da origem do
clipe para mover os lutadores. O avanço de Akira começa em `0x6f1`, mesmo
ID do Arcade. A origem horizontal é removida da pose de caminhada porque
o deslocamento já entra na posição usada pelo desenho e pelo teste de
contato. A seleção do passo depende da direção solicitada, de forma que a
separação entre lutadores não inicie uma animação de caminhada.

O SDL consome o direcional na atualização seguinte. Durante o passo,
acumula o deslocamento local do clipe e usa a posição efetiva nas cápsulas
e no desenho. Consolida a origem ao encerrar o passo ou completar um ciclo.
O CSV inclui as duas posições. As colunas `x,y,z` correspondem à origem
consolidada que o exportador retail lê em `actor + 0x10`. As colunas
`effective_x,effective_y,effective_z` mostram onde o SDL usa a pose.

No teste de 47 ticks, a animação de avanço começa no tick 15 e a origem
de Akira muda no tick 35 nas duas execuções. O avanço consolidado foi
0,629168 no SDL e 0,682396 no Dreamcast, com diferença máxima de 0,053228
em X. Reproduza o teste com `arcade-check` acima e grave o resultado
em `build/physics-arcade-step-origin`.

A separação horizontal do SDL usa também a diferença de altura do chão
sob os dois lutadores. O teste de regressão cobre duas bases próximas em
níveis diferentes. A geometria de separação continua sendo uma aproximação
da luta independente.

Os testes de [sonda de ringue](native_ring_probe.md), terreno e colisão de
pose continuam úteis para localizar a origem de um desvio do rastro completo.
