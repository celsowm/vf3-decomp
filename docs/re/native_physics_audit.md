# Comparação da física do SDL com o Dreamcast

O `vf3port --physics-trace` registra o estado inicial e uma linha por
lutador após cada tick de simulação. O mesmo caminho do jogo roda a
movimentação, testa a geometria de contato e avança a pose. O CSV inclui
origem consolidada no mundo, posição efetiva usada pelo desenho e pelas
cápsulas, altura da pose, vida, orientação,
defesa, ação, contato, bloqueio, animação e resultado da rodada.
`--physics-input` aceita uma linha por tick com máscaras hexadecimais de
`src/native/fight.h`. Uma máscara substitui a entrada do jogador e deixa o
oponente sob a CPU. Duas máscaras separadas por vírgula controlam os dois
lutadores. Por exemplo, `10,40` pede soco para o primeiro e defesa para o
segundo. Use duas máscaras em todos os ticks para repetir as decisões dos
dois lados. O CSV registra a entrada por ator, quem recebeu entrada externa,
contra golpe, dano efetivo, número da rodada e tempo restante.

## Repetibilidade do combate nativo

Este roteiro aproxima os dois lutadores e testa uma defesa em ST0C.
`compare-native` compara todas as colunas e aponta o primeiro tick e ator
que divergem. Retorna 1 se houver divergência e 2 se um evento exigido não
ocorrer. Com 55 ticks, o primeiro contato e bloqueio ocorrem no tick 33.

```powershell
$pad = for ($tick = 1; $tick -le 55; ++$tick) {
    if ($tick -le 24) { '2,2' }
    elseif ($tick -eq 25) { '10,40' }
    else { '0,40' }
}
$pad | Set-Content build/scripted-pair-input.txt -Encoding ascii
$env:SDL_VIDEODRIVER = 'dummy'
$env:SDL_AUDIODRIVER = 'dummy'
foreach ($run in 'a', 'b') {
    .\build\vf3port.exe build/vf3_assets.vfa --stage ST0C --frames 55 `
        --physics-input build/scripted-pair-input.txt --physics-trace "build/scripted-pair-$run.csv"
}
python tools/physics_audit.py compare-native build/scripted-pair-a.csv build/scripted-pair-b.csv --require-event blocked
```

## Hitstop de prévia

O SDL aceita `--preview-hitstop-hit N` para acertos e
`--preview-hitstop-block N` para golpes defendidos. Cada opção começa em
zero. Os valores são parâmetros de prévia e a duração retail ainda precisa
ser medida. O contato resolve o dano no tick de impacto e a pausa começa no
tick seguinte. Durante a pausa, posição, animação e cronômetro ficam
congelados. A simulação continua lendo os controles e guarda comandos de
ataque elegíveis para a retomada. Basta um impacto por golpe, e a rodada
encerra imediatamente em caso de KO, ring-out ou tempo esgotado.

No roteiro acima, acrescente `--preview-hitstop-block 3` às duas execuções
e `--require-event hitstop` ao comparador. O CSV mostra `hitstop_remaining`
igual a 3 no tick 33, com `hitstop` ativo nos ticks 34, 35 e 36. O relógio
volta a avançar no tick 37. A coluna `hitstop_remaining` conta os ticks de
pausa ainda por executar após a linha atual.

Em ST0B, o teste abaixo cobre o replay de plataforma e a resposta
interativa de prévia. O bloqueio ocorre no tick 33. Nos ticks 34 a 36,
a amostra da plataforma, as duas alturas efetivas, a animação e o
cronômetro ficam congelados. As plataformas e o jogo retomam no tick 37.
O renderizador mantém a última pose simulada durante os ticks congelados.

```powershell
python tools/st0b_hitstop_audit.py build/st0b-hitstop-audit
```

O teste de movimentação usa os dois lutadores do SDL nos 13 estágios
aceitos por `--stage`. Cobre recuo, diagonal, continuação em profundidade
após soltar o eixo horizontal, reversão em profundidade, avanço e
imobilidade sustentada após soltar o controle.

```powershell
python tools/physics_audit.py locomotion-check build/sdl-locomotion-stages
```

## Golpes básicos no SDL

```powershell
python tools/physics_audit.py basic-strikes-check build/basic-strikes-check
```

O teste executa 12 replays em ST0C sem uma tabela de prévia. Para cada
soco e chute de Akira e Wolf, verifica acerto, bloqueio e erro fora de
alcance. A entrada ocorre no tick 25. A tabela indica o primeiro
contato esperado nos roteiros de acerto e bloqueio.

| Lutador | Golpe | Clipe | Tick do contato | Dano no acerto |
| --- | --- | ---: | ---: | ---: |
| Akira | Soco | 1583 | 33 | 12 |
| Akira | Chute | 435 | 38 | 25 |
| Wolf | Soco | 1553 | 36 | 14 |
| Wolf | Chute | 544 | 40 | 30 |

O relatório também exige vida intacta no bloqueio e no erro, um único
contato nos casos aplicáveis e volta ao estado neutro no tick de
recuperação. Os roteiros e CSVs ficam no diretório de saída.

Com `--retail-captures extract/analysis`, o mesmo teste verifica os quatro IDs
de clipe nas capturas de Normal Mode. Ele confere o botão entregue, compara
os dois lutadores com a captura neutra antes do comando e registra o primeiro
clipe divergente do lutador controlado. As capturas são de ST09 contra Pai,
enquanto o teste local usa Akira contra Wolf em ST0C. A comparação entre as
duas partidas cobre a seleção dos clipes. O contato e o dano são verificados
nos roteiros locais.

## Projeção básica no SDL

```powershell
python tools/physics_audit.py basic-throws-check build/basic-throws-check `
    --retail-captures extract/analysis
```

As capturas `normal-fight-akira-404` e `normal-fight-wolf-404` registram
`P+G`, a entrada de guarda `0x093` e o início de `0x52b` no frame seguinte.
Pai mantém 201 de vida nos dois casos.

Em ST0C, o SDL seleciona `0x52b` diretamente ao receber `P+G`. O teste
verifica em ambos os lados o acerto contra a guarda no tick 32 com 24 de dano
e a tentativa fora de alcance sem contato. Esses valores são da prévia do
SDL. O relatório registra os roteiros locais e a sequência capturada em
Normal Mode.

Uma nova rodada no Flycast testou `P+G` nos polls 2310, 2322 e 2355 do
mesmo percurso de Akira. A entrada `0x404` chegou nos três polls. Akira
ainda estava nos clipes `0x06d` ou `0x63e`, e os dois atores seguiram as
mesmas transições da captura neutra na janela comparada. Pai permaneceu
com 201 de vida.

No poll 2466, após Akira sair de `0x63e`, a projeção acertou em ST09.
O comando passou por `0x093` no frame de jogo 988. No frame 989, Akira
iniciou `0x09c1` e Pai iniciou `0x000a`, ambos no frame 1 do clipe. Os
dois avançam juntos por 73 frames. Pai perde 20, 10 e 10 de vida nos
frames 40, 47 e 62 do par, de 201 para 161, e passa a `0x006d` no frame
de jogo 1062. A auditoria usa a captura neutra para verificar o estado
anterior ao comando e exige as transições dos dois atores no mesmo frame.

```powershell
$env:Path = 'C:\msys64\ucrt64\bin;' + $env:Path
python tools/normal_fight_probe.py akira throw extract/analysis/normal-throw-2466-ucrt `
    --poll 2466 --timeout 50 --compare extract/analysis/normal-fight-akira-neutral `
    --emulator extract/analysis/normal-fight-akira-404/flycast.exe
python tools/physics_audit.py throw-timing extract/analysis/normal-throw-2466-ucrt/arcade_polls.csv `
    --neutral extract/analysis/normal-fight-akira-neutral --start 2466 --ticks 76
```

A abertura fornece um caso de animações pareadas. Wolf entra em `0x0b1c`
e Akira em `0x0b1d` na atualização TA 770. No checkpoint TA 778 ambos
estão no frame 9 com 201 de vida. O `intro-check` registra a vida lida da
RAM junto com a comparação de pose da abertura.

```powershell
$env:SDL_VIDEODRIVER = 'dummy'
$env:SDL_AUDIODRIVER = 'dummy'
$env:VF3_TITLE_POSE_TRACE = '1'
.\build\vf3port.exe --title-field 1887 --capture build/intro-wolf-throw.png `
    2> build/intro-wolf-throw.log
python tools/physics_audit.py intro-check --checkpoint 778 `
    extract/analysis/intro_wolf_attack_778/reference_state.bin `
    build/intro-wolf-throw.log
```

## Capturas de Normal Mode para o elenco

O `normal_fight_probe.py` percorre as 12 posições a partir do roteiro
`vf3_select_roster_polls.txt`. Cada captura valida a identidade do jogador
quando os dois atores chegam à luta ativa. O relatório da bateria também
confere os modelos e texturas base de corpo e rosto no VFA.

```powershell
$env:Path = 'C:\msys64\ucrt64\bin;' + $env:Path
$reference = 'extract/analysis/normal-fight-akira-404/flycast.exe'
python tools/normal_fight_probe.py all neutral extract/analysis/normal-roster-v1 `
    --jobs 4 --timeout 55 --emulator $reference
python tools/normal_fight_probe.py all punch extract/analysis/normal-roster-punch-v1 `
    --compare extract/analysis/normal-roster-v1 --jobs 4 --timeout 55 --emulator $reference
```

Use `--reuse` para auditar capturas já gravadas. Um teste de comando pode
usar `punch`, `kick`, `throw` ou `guard`. Com `--compare`, a ferramenta
valida o botão recebido e registra a primeira mudança de clipe do jogador
em relação à captura neutra correspondente. Para os novos lutadores, a
entrada padrão é 24 polls depois do primeiro poll observado em luta ativa.
Use um lutador individual com `--poll` para investigar outro momento.
Use `--jobs 1` para abrir uma instância do Flycast por vez.

## Capturas no Training original

O roteiro desce duas vezes no menu principal e confirma jogador, oponente
e estágio. A captura registra a transição `(23, 3) → (6, 3)` no poll 1465
e a luta ativa no poll 2170 para Akira. Um toque para a direita no poll 930
seleciona Pai, cuja luta fica ativa no poll 2205. O Training exibe os comandos
executados. [Manual Dreamcast, seção Training Mode](https://www.digitpress.com/library/manuals/dreamcast/virtua_fighter_3tb.pdf#page=7)

```powershell
$env:Path = 'C:\msys64\ucrt64\bin;' + $env:Path
$reference = 'extract/analysis/normal-fight-akira-404/flycast.exe'
$script = 'tools/vf3_training_probe_polls.txt'
Get-Content -LiteralPath $script | ForEach-Object {
    if ($_ -like '1000 *') { '930 935 80' }
    $_
} | Set-Content -LiteralPath build/training-pai-probe.pad -Encoding ascii

foreach ($case in @(@{ out='training-route-v1'; pad=$script; suite='vf3_training_probe_cases.json' },
                    @{ out='training-pai-v1'; pad='build/training-pai-probe.pad'; suite='vf3_training_pai_cases.json' })) {
    $out = "extract/analysis/$($case.out)"
    python tools/flycast_capture.py --emulator $reference --hle-bios --arcade-trace `
        --arcade-pad $case.pad --reference-title --reference-ta-word 0xdeadbeef `
        --reference-frame 1000 --timeout 62 --out $out
    python tools/physics_audit.py training-check "$out/arcade_polls.csv" "tools/$($case.suite)"
}
```

`training-check` verifica a transição para o modo, as duas identidades,
o estágio e as máscaras recebidas em todos os polls de cada caso. Em cada
faixa de input, o início é inclusivo, o fim exclusivo e a máscara é decimal
no JSON. As primeiras transições devem corresponder à lista esperada de
clipes. O caso também pode especificar `opponent_motions` para conferir a
reação da vítima. O resultado mede a cobertura dos casos declarados.

## Campanha diferencial de Training

Para regenerar as capturas estendidas, use o mesmo Flycast do roteiro acima.
Os horários são polls Maple e as máscaras do arquivo de inputs são
hexadecimais.

```powershell
$base = Get-Content tools/vf3_training_probe_polls.txt | Where-Object { [int]($_.Split()[0]) -lt 2600 }
$controls = @('2600 2605 400', '2700 2705 400', '2715 2720 400', '2850 2855 404',
              '3000 3015 20', '3015 3020 420', '3150 3155 4')
$grabs = @('2450 2455 404', '2630 2710 80', '2730 2735 404', '2960 3010 80', '3040 3045 404')
foreach ($fighter in 'akira','pai') {
    $route = @($base | ForEach-Object {
        if ($fighter -eq 'pai' -and $_ -like '1000 *') { '930 935 80' }
        $_
    })
    foreach ($batch in @(@{ name='controls'; actions=$controls }, @{ name='grabs'; actions=$grabs })) {
        $label = "training-$($batch.name)-$fighter"
        $pad = "build/$label.pad"
        $route + $batch.actions | Set-Content -LiteralPath $pad -Encoding ascii
        python tools/flycast_capture.py --emulator $reference --hle-bios --arcade-trace `
            --arcade-pad $pad --reference-title --reference-ta-word 0xdeadbeef `
            --reference-frame 1000 --timeout 55 --out "extract/analysis/$label-v1"
    }
}
```

O manifesto principal verifica 18 casos de Akira e Pai. O teste de
dois socos exige a segunda transição e a reação da vítima. O controle
de um soco rejeita a transição de continuação. Os dois casos de
aproximação exigem que atacante e vítima entrem no frame 1 no mesmo
poll. A separação registrada é a distância horizontal entre as origens
dos atores no poll imediatamente anterior ao comando.

| Lutador | P+G no início | P+G após aproximação | P+G depois do agarrão |
| --- | --- | --- | --- |
| Akira | 2,000, tentativa sem captura | 1,173, par no poll 2737 | 1,039, sem novo par |
| Pai | 2,000, tentativa sem captura | 1,171, par no poll 2736 | 1,020, sem novo par |

O alvo estava em outra animação no terceiro comando. O limiar de
alcance segue sem medição. A vida permaneceu em 201 inclusive nas
capturas bem-sucedidas de Training.
Para medir dano de agarrão, há um caso no Normal Mode registrado acima.

```powershell
python tools/training_roster_probe.py extract/analysis/training-roster-v1 `
    --expect extract/analysis/normal-roster-punch-v1/report.json --emulator $reference --jobs 4 --timeout 65
python tools/training_campaign.py tools/vf3_training_campaign.json build/training-campaign `
    --include extract/analysis/training-roster-v1/manifest.json `
    --holdout extract/analysis/normal-roster-punch-v1 --neutral extract/analysis/normal-roster-v1
.\build\vf3g782ea.exe
python tools/physics_audit.py basic-throws-check build/training-campaign-sdl-throws `
    --retail-captures extract/analysis
```

Use `--reuse` na sondagem para validar capturas existentes. Ela exige a
transição de Training, a identidade do lutador e o botão entregue.
Usa a primeira transição de Normal Mode como expectativa independente
da nova captura de Training. A campanha também revalida os controles
de Normal Mode diretamente nos pares de CSV. São 30 casos validados no
Training, incluindo um soco para cada um dos 12 lutadores, e 12 controles
do Normal Mode.

O relatório registra as entradas `0x8c0782e4` e `0x8c0782ea` do ledger
e, quando disponível, a contagem de destinos candidatos da varredura
estática no BRAF de `0x8c078396`. O replay do corpo confere registros e
RAM nos oito casos já gravados. A associação dos caminhos de comando
a lutadores, pré-condições e transições continua em aberto.

Os replays SDL são diagnósticos. A ferramenta projeta a última máscara
do grupo anterior, aponta grupos com máscaras mistas e registra a
primeira diferença de clipe, quadro de animação, vida ou ring-out.
O SDL inicia da própria luta padrão, com diferenças de identidade,
posição e estado que o relatório registra caso a caso. A projeção
Maple também precisa de uma prova de qual pacote o jogo consome.
A captura de Jacky roda em ST0B nos dois executáveis. A campanha exige
o ID do estágio capturado em todos os quadros do replay SDL. Quando o
arquivo `.st0b-platforms` acompanha o pacote de recursos, o SDL usa a
série capturada das plataformas para desenho e altura do piso.
A campanha atribui zero casos de paridade enquanto esses bloqueios
estiverem presentes.

### Replay das plataformas em ST0B

O primeiro levantamento localizou o primeiro retorno com Training ativo
no hit 111 do callback `0x0c088136`. A série abaixo pula a entrada e
captura 121 retornos consecutivos com os oito registros de plataforma.
O exportador confere a fase a cada amostra e mantém as matrizes, as
origens e as dimensões de cada região.

```powershell
$platforms = 'extract/analysis/st0b_active_platform_series'
python tools/flycast_capture.py --emulator $reference --hle-bios --arcade-trace `
    --arcade-pad extract/analysis/training-roster-v1/jac.pad --reference-frame 1000 `
    --reference-ta-word 0xdeadbeef --reference-state-pc-series 0x0c088136:1:111 `
    --reference-state-limit 121 --timeout 115 --out $platforms
python tools/stage_objects.py --platform-replay $platforms build/vf3_assets.vfa.st0b-platforms --samples 121
.\build\vf3port.exe .\build\vf3_assets.vfa --stage ST0B --frames 140 `
    --physics-trace build/st0b-platform-playback.csv --capture build/st0b-platform-playback.png
```

O SDL procura o arquivo ao lado do pacote de recursos. A opção
`--platform-replay` permite indicar outro arquivo. A coluna
`platform_sample` começa em zero, avança durante a luta e mantém a última
amostra ao terminar a série. Um novo round volta à primeira amostra.
A câmera, o desenho e a altura do piso leem o estado desse mesmo quadro.
A série segue a luta gravada. Para testar uma resposta interativa,
adicione `--platform-response-preview`:

```powershell
.\build\vf3port.exe .\build\vf3_assets.vfa --stage ST0B --platform-response-preview
```

Esse modo usa a primeira amostra como posição de repouso. Cada lutador
apoiado acrescenta uma deflexão vertical de 0,08 unidade à região em que
está. A altura percorre 15% da distância até o novo alvo por tick ativo.
Quando o lutador sai, a região retorna à altura de repouso. Um novo
round zera todas as deflexões. São parâmetros da prévia SDL. A reprodução
do movimento gravado continua disponível sem a opção.

O teste do modelo carrega duas regiões, reúne os dois lutadores em uma
delas e depois remove a carga. No SDL, um roteiro de 180 ticks levou o
jogador da região 0 à região 1. A diferença de altura entre a prévia
interativa e uma execução de repouso, com o mesmo roteiro, acompanhou
o modelo com erro máximo de 0,00000015 unidade.

### Controles de agachamento e caminhada no Flycast

As duas sondas reutilizam a seleção de Jacky e o controle neutro da série
acima. Elas trocam o soco tardio por um pulso de direção no intervalo
`[2790, 2920)`. O comparador exige o mesmo contador de jogo, a mesma fase
das plataformas e estados coincidentes antes do pulso. Ele guarda as duas
matrizes de cada região que muda e as origens, os clipes e a vida dos
dois lutadores nos 121 quadros.

```powershell
$neutral = 'extract/analysis/st0b_active_platform_series'
$route = Get-Content extract/analysis/training-roster-v1/jac.pad |
    Where-Object { [int]($_.Split()[0]) -lt 2200 }
foreach ($probe in @(@{name='depth'; mask='20'}, @{name='walk'; mask='40'})) {
    $pad = "build/st0b-$($probe.name)-pulse.pad"
    $out = "extract/analysis/st0b_$($probe.name)_response_v1"
    $route + "2790 2920 $($probe.mask)" | Set-Content -Encoding ascii $pad
    python tools/flycast_capture.py --emulator $reference --hle-bios --arcade-trace `
        --arcade-pad $pad --reference-frame 1000 --reference-ta-word 0xdeadbeef `
        --reference-state-pc-series 0x0c088136:1:111 --reference-state-limit 121 `
        --timeout 115 --out $out
    python tools/stage_objects.py --compare-platform-series $neutral $out `
        "build/st0b-$($probe.name)-response-report.json" --samples 121
}
```

No pulso `0x20`, Jacky agacha com a origem horizontal fixa. A matriz da
plataforma `0xf20` já difere um quadro após o comando. Seu maior desvio em
Y é 0,000000477 unidade, e o maior desvio de um coeficiente da base é
0,000287. As outras sete matrizes coincidem com o controle.

No pulso `0x40`, Jacky se afasta até 1,257675 unidade no plano horizontal.
A resposta aparece de novo apenas em `0xf20`, com desvio máximo de
0,00000310 unidade em Y e de 0,001728 em um coeficiente da base. Jacky e o
oponente mudam de altura, inclusive no teste de agachamento em que ambos
mantêm X/Z fixo. Os 30 quadros anteriores ao pulso coincidem em cada par.

### Altura do piso no SDL e altura dos lutadores no Flycast

O coletor exporta X/Z do lutador, Y gravado no ator e as oito regiões de
ST0B. A ferramenta SDL consulta o piso nesses mesmos X/Z, sem inicializar
outra luta. Comparei a região do mesmo retorno do callback com as regiões
do retorno anterior e do seguinte. A seleção usa o controle neutro. Os
pulsos de agachamento e caminhada servem para verificar essa seleção.

```powershell
foreach ($case in @(@{name='neutral'; dir='st0b_active_platform_series'},
                    @{name='crouch'; dir='st0b_depth_response_v1'},
                    @{name='walk'; dir='st0b_walk_response_v1'})) {
    foreach ($offset in @(-1, 0, 1)) {
        $stem = "build/st0b-$($case.name)-actor-heights-$offset"
        python tools/stage_objects.py --actor-height-inputs "extract/analysis/$($case.dir)" `
            "$stem.bin" --samples 121 --height-frame-offset $offset
        .\build\vf3nativeviewtest.exe --st0b-actor-heights "$stem.bin" |
            Set-Content -Encoding ascii "$stem.csv"
    }
}
python tools/st0b_height_audit.py build build/st0b-ground-audit-report.json
```

Em 238 amostras comparáveis por cenário, a região do retorno anterior
reduziu o erro quadrático médio de 0,004646 para 0,001860 no neutro,
de 0,004309 para 0,001569 no agachamento e de 0,004228 para 0,001507
na caminhada. O relatório também mede a variação em relação ao neutro.
A altura em RAM pertence à raiz do ator. O erro residual ainda inclui
a diferença entre a consulta do piso e a atualização dessa raiz.
A ordem das escritas precisa ser confirmada antes de alterar o loop SDL.

### Ordem do callback de plataformas

O ponto `0x0c087e4e` fica depois das chamadas para os dois atores e antes
da atualização das matrizes. A captura da caminhada no retorno
`0x0c088136` serve como segunda observação. O comparador cruza o número
do hit, o contador do jogo, a fase e os endereços dos atores. Ele compara
a primeira matriz com o retorno do quadro precedente e registra as
mudanças antecipadas na segunda matriz.

```powershell
$before = 'extract/analysis/st0b_walk_before_platform_v1'
$after = 'extract/analysis/st0b_walk_response_v1'
python tools/flycast_capture.py --emulator $reference --hle-bios --arcade-trace `
    --arcade-pad build/st0b-walk-pulse.pad --reference-frame 1000 --reference-ta-word 0xdeadbeef `
    --reference-state-pc-series 0x0c087e4e:1:148 --reference-state-limit 28 `
    --reference-write-range 0x0c1feff8 4 --out $before --timeout 110
python tools/st0b_write_order.py $before $after build/st0b-write-order-report.json `
    --samples 28 --after-skip 37
```

Nos quadros 1783 a 1810, o Y dos dois atores já está definido no primeiro
checkpoint e fica igual até o retorno. As oito primeiras matrizes mudam
entre os checkpoints em todos os 28 quadros. Nos 27 quadros em que há
também o retorno anterior emparelhado, as primeiras matrizes ainda são
as do quadro anterior no início, enquanto o coeficiente de translação Y
da segunda matriz de `0xf20` já mudou. O diário de Jacky contém a sequência
de 28 valores de Y nos stores `0x0c074816`, `0x0c07487a` e `0x0c0bf488`.
A evidência localiza a ordem observável e preserva a diferença entre os
dois conjuntos de matrizes. Ainda falta identificar os X/Z usados pela
consulta de piso que precede a escrita na raiz do ator.

### Coordenadas reais da consulta de piso

Na caminhada em ST0B, 28 checkpoints anteriores à atualização das plataformas
coincidiram por ciclo com a captura de registradores. Entre eles, nos quadros
1784 a 1810, foram pareadas 1.917 chamadas reais a `0x0c068e0e`. O relatório
guarda FR4 e FR5 na entrada, FR0 antes do `rts` em `0x0c068f8e`, o endereço de
retorno e os ciclos. O pareamento confere a ordem, PR e a diferença esperada
de quatro bytes no ponteiro da pilha.

A consulta de piso do SDL reproduziu os 1.917 retornos bit a bit com as
coordenadas capturadas e as oito matrizes principais do checkpoint anterior à
atualização. O chamador `0x0c0c681c` fez 28 consultas de apoio por lutador em
cada quadro, totalizando 1.512. O JSR desse chamador inverte o sinal do Z de
mundo. Desfeita a inversão para comparar, apenas três pontos coincidiram
exatamente com o X/Z da origem do lutador no checkpoint. A maior distância
horizontal foi 0,952084 unidade. A diferença entre a altura do piso e o Y da
origem precisa ser investigada na etapa que combina os apoios e atualiza o
lutador. O teste cobre a consulta de piso nessa janela de caminhada.

```powershell
$queries = 'extract/analysis/st0b_walk_height_queries_v1'
python tools/flycast_capture.py `
    --emulator extract/analysis/normal-fight-akira-404/flycast.exe `
    --hle-bios --arcade-trace --arcade-pad build/st0b-walk-pulse.pad `
    --reference-frame 1840 --reference-ta-word 0xdeadbeef --reference-state-ta 1802 `
    --reference-state-pc-series 0x0c068e0e:1:0:1 `
    --reference-state-pc-series 0x0c068f8e:1:0:1 `
    --reference-state-pc-series 0x0c087e4e:1:0:1 --out $queries --timeout 115
python tools/st0b_height_queries.py $queries extract/analysis/st0b_walk_before_platform_v1 `
    build/st0b-height-queries.json build/st0b-height-queries.bin --samples 28
.\build\vf3nativeviewtest.exe --st0b-heights build/st0b-height-queries.bin
```

### Do apoio à raiz do lutador

Nos quadros 1784 a 1810, o diário de registradores associa as 28 alturas de
cada ator às escritas consecutivas em `actor + 0x15a8`. Os índices 19 e 26
fornecem as duas alturas ordenadas em `0x0c0c689e`. O original combina esse
par em `0x0c0c6dc8` com o peso `0x3e199999` (aproximadamente 0,15) nesta
janela. Em seguida, subtrai o Y anterior, limita o ajuste a aproximadamente
±0,02 e grava o ajuste em `actor + 0x13ac`. `0x0c074816` e `0x0c074822`
somam esse ajuste ao Y dos dois lutadores. O deslocamento vertical da
integração de movimento e a correção mútua foram zero nos 54 casos.

`st0b_root_audit.py` confirma os retornos da consulta, as escritas no vetor,
a fusão, o limite, a soma e os bits finais da raiz nos checkpoints de RAM.
Para esta janela, o ajuste do Jacky variou de −0,005468369 a +0,001075745
unidade. O do oponente variou de −0,005387783 a +0,000332355.

O mesmo relatório confirmou as escritas da integração horizontal nos dois
lutadores. No quadro 1805, Jacky passa da animação `0x6fc` para `0x6fd` e o X
passa de −1 para −1,649999976. `0x0c0ad284` copia esse valor de
`actor + 0x430` para a raiz. As quatro escritas seguintes de X preservam
o valor. A captura de origem da pose abaixo fixa a ordem dessa cópia.

```powershell
$env:Path = 'C:\msys64\ucrt64\bin;' + $env:Path
$base = 'extract/analysis'
$reference = "$base/normal-fight-akira-404/flycast.exe"
$common = @('--emulator', $reference, '--hle-bios', '--arcade-trace',
    '--arcade-pad', 'build/st0b-walk-pulse.pad', '--reference-ta-word', '0xdeadbeef',
    '--reference-state-ta', '1802', '--reference-state-pc-series', '0x0c087e4e:1:0:1')
python tools/flycast_capture.py @common --reference-frame 1815 `
    --reference-state-pc-series 0x0c0c6e52:1:0:1 --reference-state-pc-series 0x0c074816:1:0:1 `
    --reference-state-pc-series 0x0c074822:1:0:1 --reference-state-pc-series 0x0c07487a:1:0:1 `
    --reference-state-pc-series 0x0c0bf488:1:0:1 --reference-write-range 0x0c1feff4 12 `
    --out "$base/st0b_walk_root_pipeline_v1" --timeout 95
python tools/flycast_capture.py @common --reference-frame 1808 `
    --reference-state-pc-series 0x0c0c6dc8:1:0:1 --reference-state-pc-series 0x0c0c689e:1:0:1 `
    --reference-state-pc-series 0x0c0c6820:1:0:1 --reference-state-pc-series 0x0c0bf482:1:0:1 `
    --reference-state-pc-series 0x0c0bf48c:1:0:1 --reference-state-pc-series 0x0c074872:1:0:1 `
    --reference-state-pc-series 0x0c074884:1:0:1 --out "$base/st0b_walk_support_mix_v1" --timeout 105
python tools/flycast_capture.py @common --reference-frame 1808 `
    --reference-state-pc-series 0x0c0bf1b8:1:0:1 --reference-state-pc-series 0x0c0bf45c:1:0:1 `
    --reference-state-pc-series 0x0c0bf484:1:0:1 --reference-write-range 0x0c201230 12 `
    --out "$base/st0b_walk_step_sources_v1" --timeout 105
python tools/flycast_capture.py @common --reference-frame 1830 --reference-state-limit 36 `
    --reference-write-range 0x0c1ff414 12 --out "$base/st0b_walk_anchor_writes_v1" --timeout 95
python tools/st0b_root_audit.py "$base/st0b_walk_root_pipeline_v1" "$base/st0b_walk_support_mix_v1" `
    "$base/st0b_walk_step_sources_v1" "$base/st0b_walk_anchor_writes_v1" `
    "$base/st0b_walk_before_platform_v1" build/st0b-height-queries.json build/st0b-root-audit.json --samples 28
```

### Origem do primeiro passo do Jacky

No quadro 1804 do Training, a animação `0x6fc` chega à amostra 28. O
decodificador `0x0c09d7fc` grava Z local −0,65 e `0x0c09d412` inverte o
sinal para +0,65. A primeira transformação de `seven_pass` usa a linha
`[0, 0, −1, −1]` para produzir X de mundo −1,649999976. A rotina de pose
carrega a translação de `actor + 0x1efc`, salva no stack e a preserva até
copiar a matriz para `actor + 0x400`, com X em `+0x430`. A última cópia
do quadro 1804 termina no ciclo `10248157248`. A transição para `0x6fd`
grava a raiz no ciclo `10257703680`, antes das novas passagens de pose do
quadro 1805.

O relatório verifica 10 passagens da pose nos quadros 1803 a 1807. Com
`--verify-mt`, ele confere a tabela de slots de `MTAKIJAC.BIN` contra a RAM
e compara os três canais locais do avaliador nativo com os do Flycast.
Os 15 valores coincidiram bit a bit, incluindo o zero negativo em Z na
primeira amostra de `0x6fd`. Essa verificação cobre o trecho capturado e
mede o que a troca de animação consome da pose precedente.

```powershell
$base = 'extract/analysis'
$common = @('--emulator', "$base/normal-fight-akira-404/flycast.exe", '--hle-bios', '--arcade-trace',
    '--arcade-pad', 'build/st0b-walk-pulse.pad', '--reference-ta-word', '0xdeadbeef',
    '--reference-frame', '1828', '--reference-state-pc-series', '0x0c087e4e:1:0:1')
python tools/flycast_capture.py @common --reference-state-ta 1827 `
    --reference-state-pc-series 0x0c09eb3a:1:0:1 --reference-state-pc-series 0x0c09eb42:1:0:1 `
    --reference-state-pc-series 0x0c09ed0e:1:0:1 --reference-state-pc-series 0x0c09d514:1:0:1 `
    --reference-state-pc-series 0x0c09e49e:1:0:1 --reference-state-pc-series 0x0c0ad284:1:0:1 `
    --reference-write-range 0x0c200ee0 12 --out "$base/st0b_walk_pose_source_v1" --timeout 115
python tools/flycast_capture.py @common --reference-state-ta 1825 `
    --reference-state-pc-series 0x0c09da92:1:0:1 --reference-state-pc-series 0x0c09db9e:1:0:1 `
    --reference-state-pc-series 0x0c0aa46e:1:0:1 --reference-write-range 0x0c200ce8 12 `
    --out "$base/st0b_walk_pose_local_v1" --timeout 100
python tools/st0b_pose_source_audit.py "$base/st0b_walk_pose_source_v1" "$base/st0b_walk_pose_local_v1" `
    "$base/st0b_walk_before_platform_v1" build/st0b-root-audit.json build/st0b-pose-source-audit.json `
    --frames 1803 1807 --verify-mt build/vf3mtmotiondump.exe build/vf3_assets.vfa extract/gamedata/MTAKIJAC.BIN
```

### Sequência da caminhada até soltar o direcional

`st0b_walk_transitions.py` cruzou 121 checkpoints, quadros 1746 a 1866,
com o diário de escritas e uma execução neutra. A raiz horizontal do Jacky
mudou em dois quadros. Na execução neutra, ficou fixa em todo o intervalo.

| Quadro | Animação | X/Z da raiz após a troca |
|---:|---|---|
| 1777 | `0x954` → `0x6fc` | (−1, 0), sem deslocamento |
| 1805 | `0x6fc` → `0x6fd` | (−1,649999976, 0) |
| 1820 | `0x6fd` → `0x954` | (−2,256578922, −0,052500006) |

O poll 2920 solta o direcional. No quadro 1820, `0x0c0ad284` e
`0x0c0ad28c` copiam X/Z da matriz anterior `(−2,040042162, 0)`.
O trecho de `0x0c0af734` lê o deslocamento local
`(+0,052500006, −0,216536909)` e usa o ângulo `0xc000`. A rotação produz
`(+0,216536909, +0,052500006)`. A subtração em precisão simples com
arredondamento rumo a zero reproduz os dois valores escritos na raiz.
O primeiro passo passou pela mesma correção com deslocamento zero.

```powershell
$base = 'extract/analysis'
$common = @('--emulator', "$base/normal-fight-akira-404/flycast.exe", '--hle-bios', '--arcade-trace',
    '--arcade-pad', 'build/st0b-walk-pulse.pad', '--reference-ta-word', '0xdeadbeef')
python tools/flycast_capture.py @common --reference-frame 1828 --reference-state-ta 1740 `
    --reference-state-pc-series 0x0c09e49e:1:0:1 --reference-state-pc-series 0x0c0ad284:1:0:1 `
    --reference-state-pc-series 0x0c0af7b0:1:0:1 --reference-state-pc-series 0x0c0ad2bc:1:0:1 `
    --reference-state-pc-series 0x0c088136:1:0:1 --reference-state-pc-series 0x0c0afea8:1:0:1 `
    --reference-write-range 0x0c1feff4 12 --out "$base/st0b_walk_transitions_v1" --timeout 115
python tools/flycast_capture.py @common --reference-frame 1832 --reference-state-ta 1828 `
    --reference-state-pc-series 0x0c0af78e:1:0:1 --reference-state-pc-series 0x0c0af794:1:0:1 `
    --reference-state-pc-series 0x0c0af7b0:1:0:1 --out "$base/st0b_walk_rotated_offset_v1" --timeout 110
python tools/st0b_walk_transitions.py "$base/st0b_walk_transitions_v1" "$base/st0b_walk_response_v1" `
    "$base/st0b_active_platform_series" build/st0b-walk-transitions.json `
    --local-capture "$base/st0b_walk_rotated_offset_v1"
```

## Comandos direcionais de prévia

O projeto já tem dois caminhos de combate. O executável `vf3` reproduz
ticks capturados pelo dispatcher em `src/fight`. O executável `vf3port`
roda a luta jogável por `vf3_native_fight_step_pair` ou
`vf3_native_fight_step_with_contact`. Nesse segundo caminho, o banco
já lê de `MOTHEAD.BIN` as janelas ativas e o dano dos socos e chutes
básicos de Akira e Wolf. O teste `--fight-contacts` verifica esses
quatro registros e mede as cápsulas. A auditoria abaixo cobre as
regras configuradas pelo SDL. A cobertura dos ticks executados pelo
dispatcher é registrada no [plano do runtime](plan_native_slice.md).

Um chamador da API C pode instalar uma tabela em `preview_commands` e
preencher `preview_command_count` para cada lutador. Cada regra descreve
uma sequência de direções, uma janela de até 32 ticks, o ataque que
dispara a regra e o ataque resultante. A primeira regra compatível tem
prioridade. Sem correspondência, vale a ação do botão ou da combinação
pressionada. A tabela padrão está vazia.

A direção é relativa ao oponente no eixo horizontal e à arena no eixo
de profundidade. Uma máscara pode combinar os eixos para indicar uma
diagonal. A sequência termina no tick do botão, aceita direção mantida
como uma única etapa e consome o histórico ao casar. O histórico é
independente por lutador, recebe amostras durante hitstop e é limpo a
cada nova rodada.

Uma regra de soco, chute ou projeção também aceita um perfil opcional em `strike`.
`first` e `end` delimitam a janela ativa em ticks, incluindo `first` e
excluindo `end`. `duration` inclui a recuperação. O perfil fornece dano
e vulnerabilidade de socos e chutes a contra-ataque. O golpe mantém o
perfil de cápsulas e reação da categoria escolhida. Um clipe opcional em
`motion`, carregado com `vf3_native_move_motion_load`, define a animação
e o quadro usado no primeiro tick ativo. Sem clipe próprio, vale o
clipe da categoria. Uma regra sem direções e com janela zero aceita
qualquer direção. O buffer preserva a ação, o perfil e o clipe durante
hitstop e recuperação. O chamador mantém os dados disponíveis enquanto
a regra estiver instalada ou o ataque estiver na fila ou em execução.

### Carregar um repertório no SDL

`vf3port --preview-moves arquivo.txt` aceita uma linha por regra, com os
campos separados por espaços. Comentários começam com `#`. As regras
são avaliadas na ordem do arquivo para cada assento, 1 ou 2. Para testar
o segundo assento, use um replay com duas máscaras.

```text
# assento gatilho ação janela primeiro fim duração dano vulnerável clipe impacto direções
1 1 1 2 8 10 32 19 1 0 0 0/2
2 3 3 0 7 9 38 21 0 0 0 -
```

Gatilho e ação usam `1` para soco, `2` para chute e `3` para projeção.
Os campos numéricos são decimais. As direções são máscaras hexadecimais
separadas por `/`, da mais antiga até o tick do gatilho. Use `-` com
janela zero para aceitar qualquer direção. Clipe e impacto iguais a
zero usam a animação da ação base. Para fornecer outro clipe, use o ID
no mesmo arquivo MT do banco de combate e o quadro de impacto a partir
de 1. Um arquivo inválido encerra a execução com o número da linha.

Para socos e chutes cujo clipe já tem um registro de golpe no
`MOTHEAD.BIN` do pacote, a forma abreviada é
`assento gatilho ação janela clip=ID direções`. Por exemplo,
`1 2 1 0 clip=1583 - id=101` liga o botão de chute ao perfil e ao clipe
de soco indicado. O carregador lê a janela ativa, o dano e a
vulnerabilidade a contra-ataque pelo mesmo leitor dos golpes básicos.
A duração vem do MT, e a animação avança um quadro por tick de ação.
A linha continua definindo o comando e a categoria de contato. Clipe
sem registro de golpe ou com janela fora da duração causa erro de
carregamento. Projeções continuam usando a forma numérica.

Depois das direções, a linha aceita campos opcionais:

- `id=10` identifica um golpe dentro do assento.
- `chain=10:10:14` casa enquanto o golpe de ID 10 está nos ticks de ação
  10 a 13. O novo golpe começa imediatamente, inclusive no primeiro
  tick após hitstop se o comando foi recebido durante a pausa.
- `hits=9:10:11/14:16:8` acrescenta duas janelas de soco ou chute.
  Cada entrada contém primeiro tick, fim exclusivo e dano. São aceitas
  até oito janelas adicionais, em ordem e sem sobreposição. Cada janela
  resolve contato uma vez, inclusive contra defesa.
- `escape=2` permite escapar de uma projeção no tick do contato ou no
  tick anterior. Use B no teclado, o botão superior esquerdo no controle
  ou a máscara hexadecimal `400` no replay. O escape exige uma nova
  pressão e um lutador em pé e livre para agir. O hitstop pausa a janela.
  O CSV registra `escaped=1` no ataque, com dano zero.
- `victim=ID` seleciona o clipe de reação de quem recebe uma projeção.
  O clipe do mesmo MT toca a um quadro por tick e define a duração da
  reação. Escape, erro e KO seguem suas respectivas regras.
- `damage_at=2:5/4:7` acrescenta 5 e 7 de dano dois e quatro ticks após
  o contato. Requer `victim=ID`. Use o campo de dano principal para o
  dano imediato e `0` quando todo o dano vier depois. São aceitos até
  oito eventos com atrasos positivos e crescentes, dentro da duração
  da reação. O hitstop pausa a contagem. Depois da captura, os eventos
  seguem a reação sem novo contato. Na linha da vítima, o CSV registra
  o dano efetivo de cada evento em `throw_damage_taken`.

Em ST0C, use a tabela a seguir para reproduzir as três regras.

```text
1 1 1 0 8 9 32 19 1 1583 9 - id=10 hits=9:10:11
1 2 1 0 8 10 32 13 1 1583 9 - id=11 chain=10:10:14
1 3 3 0 8 10 38 21 0 0 0 - id=12 escape=2
```

Nos primeiros 24 ticks, use `2,2` para aproximar os lutadores. Na
primeira execução, use `10,40` no tick 25, `20,40` no tick 35 e
`0,40` nos demais. O CSV registra golpes defendidos nos ticks 33, 34
e 43. Na segunda, use `200,40` no tick 25, `0,440` no tick 33 e
`0,40` nos demais. O escape ocorre no tick 33.

### Verificar a cobertura da tabela

Salve a tabela em `moves.txt` e os dois roteiros em `chain.txt` e
`escape.txt`. Para o terceiro roteiro, `throw.txt`, repita o segundo
trocando `0,440` por `0,40` para permitir que a projeção acerte.

```powershell
python tools/physics_audit.py repertoire-check moves.txt build/moves-report chain.txt escape.txt throw.txt
```

O verificador exige um `id` por regra e usa a mesma tabela em todas as
execuções. O relatório registra o primeiro replay e tick em que cada
golpe começou e cada janela registrou contato, inclusive contra defesa.
Para projeções com `escape`, exige também um escape em outra tentativa.
Com `victim`, exige que o clipe apareça no alvo no tick do contato.
Retorna 0 quando todos os casos apareceram, 2 se faltar algum caso e 3
para erros de execução ou formato. O CSV exporta `move_started`,
`contact_move` e `contact_window` para localizar os eventos. Essa
cobertura valida as regras fornecidas e seus roteiros de teste.

`cmake --build build --target vf3nativefight` e
`.\build\vf3nativefight.exe` exercitam regras sintéticas para os dois
lados, incluindo prioridade, expiração, rematch, hitstop, encadeamento,
múltiplos impactos e escape. Com o pacote de dados
local, `.\build\vf3nativeviewtest.exe --fight-contacts build/vf3_assets.vfa`
também verifica as cápsulas no tick de impacto.

O SDL aplica essas tabelas aos assentos e aceita os golpes durante input
controlado. A CPU mantém suas decisões próprias. As reações usam a
categoria do golpe e as projeções usam a geometria já disponível.
Essas regras são de prévia. A validação do Dreamcast cobre os casos
descritos abaixo.

## Comparação com o Dreamcast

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

### Caminhada ST0B pelo controle jogável do SDL

`st0b_sdl_walk_audit.py` executa o `vf3port` com o direcional e novamente
com o controle neutro. As duas execuções passam pelo loop normal de luta,
com as máscaras entregues por `--physics-input`. O oponente recebe entrada
zero e ambas usam a série neutra das plataformas de ST0B. O script verifica
o tick, o estágio, a fase, as entradas dos dois lutadores e o índice de
plataforma antes de calcular a diferença de raiz entre cada par de execuções.

```powershell
$base = 'extract/analysis'
python tools/st0b_sdl_walk_audit.py "$base/st0b_walk_response_v1" `
    "$base/st0b_active_platform_series" build/st0b-sdl-walk-audit
```

Os 121 quadros começam no quadro 1746 do Dreamcast. O pulso à esquerda
ocupa os ticks 31 a 73. A raiz horizontal consolidada muda pela primeira
vez no tick 59 nas duas execuções. No tick 74, correspondente à soltura,
a diferença em relação ao neutro é (−0,650000, 0) no SDL e
(−1,256579, −0,052500) no Dreamcast. Ao fim da janela, o SDL registra
(−0,877749, 0) e o Dreamcast mantém o valor da soltura.

O relatório é diagnóstico. O SDL usa Akira e Wolf, enquanto a captura
usa Jacky e o oponente de seletor 14. As condições iniciais de luta
também diferem. O resultado mede a resposta ao direcional do caminho
jogável nessa configuração. A movimentação do SDL permanece como prévia.

### Fase da caminhada diagonal

O avanço de Akira em Arcade, medido com `arcade-check` acima, confirma um
desvio horizontal mesmo com o mesmo jogador. As duas raízes se movem no
tick 35, com deltas de 0,629168 no SDL e 0,682396 no Dreamcast. A origem
inicial e o oponente diferem. Em ST0B, Jacky sai do passo com uma correção
rotacionada sobre a pose anterior, registrada por `st0b_walk_transitions.py`.
O SDL consolida o deslocamento já acumulado a partir do clipe. Essa
comparação explica a diferença de caminhos de cálculo, com elencos diferentes.

O teste de luta também encontrou um defeito próprio da prévia. Ao adicionar
profundidade enquanto o passo horizontal já estava em curso, o SDL usava a
fase horizontal para amostrar o deslocamento lateral. O SDL agora inicia a
fase lateral na própria entrada, mantém a fase ao soltar somente o eixo
horizontal e reinicia na inversão lateral. A regressão
`check_diagonal_motion_step` em `vf3nativefight.exe` cobre as três transições.
O CSV do pulso exclusivamente horizontal em ST0B ficou idêntico após a
correção.

```powershell
(@('1,0')*12 + @('9,0')*15 + @('8,0')*8 + @('4,0')*8 + @('0,0')*5) |
    Set-Content build/st0b-diagonal-pad.txt -Encoding ascii
.\build\vf3port.exe build/vf3_assets.vfa --stage ST0B --frames 48 `
    --physics-input build/st0b-diagonal-pad.txt --physics-trace build/st0b-diagonal-sdl.csv
```

### Evidência que falta para validar a movimentação

O primeiro caso a fechar é o avanço e a soltura de Akira em ST0C. No
replay de 47 ticks, o SDL e o Dreamcast entram em `0x6f1` no tick 15 e
voltam a `0x41a` no tick 35. Nesse tick, a raiz consolidada passa de −1
para −0,370832 no SDL e para −0,317604 no Dreamcast. O caso registra
também uma diferença vertical de aproximadamente 0,015248 na origem,
antes de qualquer comando. O adversário difere e o CSV original dessa
execução omite a fase do clipe.

A captura interpretada de Akira já separa duas escritas da soltura:
`0x0c0ad284` copia a raiz da pose anterior e `0x0c0af7b0` grava o valor
após a correção, coberta isoladamente pelo replay de `af734`. Na nova
captura com o pulso alinhado pela fase, Akira sai de `0x6f1` na fase 20
e entra em `0x41a` na fase 1, como no SDL. A raiz X da pose anterior
é −0,3708325624. O SDL termina em −0,3708320260, a 0,0000005364 desse
valor. O Dreamcast subtrai o deslocamento rotacionado
(−0,0532284640, +0,0000017602) em X/Z e termina em
(−0,3176040947, −0,0000017602). O verificador reproduz o resultado bit a
bit e confirma os mesmos bits de X/Y/Z no CSV original dos 47 ticks.

```powershell
$base = 'extract/analysis'
$capture = "$base/st0c_akira_walk_release_v1"
Get-Content tools/vf3_arcade_menu_polls.txt | Set-Content build/st0c-akira-walk-held.pad -Encoding ascii
Add-Content build/st0c-akira-walk-held.pad '2228 2308 80' -Encoding ascii
python tools/flycast_capture.py --emulator "$base/normal-fight-akira-404/flycast.exe" `
    --hle-bios --arcade-trace --arcade-pad build/st0c-akira-walk-held.pad `
    --reference-frame 1250 --reference-ta-word 0xdeadbeef --reference-state-ta 850 `
    --reference-state-pc-series 0x0c09e49e:1:0:1 --reference-state-pc-series 0x0c0ad284:1:0:1 `
    --reference-state-pc-series 0x0c0af7b0:1:0:1 --reference-state-pc-series 0x0c0ad2bc:1:0:1 `
    --reference-write-range 0x0c1feff4 12 --out $capture --timeout 115
$traces = 'build/physics-arcade-akira-current'
python tools/walk_release_audit.py $capture "$traces/dreamcast.csv" "$traces/sdl.csv" `
    build/st0c-akira-release-audit.json --press 2228 --end 2314 --tick 35 --actor-address 0x0c1fefe4
```

As colunas `effective_x/y/z` do SDL precisam de uma referência própria da
pose ou da geometria de contato. O rastro Maple só fornece a raiz
consolidada.

Uma validação da movimentação começa com a mesma dupla, estágio,
origens, orientação e quadro de entrada. Em seguida, verifica por tick
o clipe e sua fase, a raiz consolidada e a posição efetiva das cápsulas
e do desenho. O primeiro trecho deve incluir repouso, início do passo,
ciclo completo e soltura. Recuo, reversão, diagonal e terreno móvel
precisam de casos próprios para ampliar o escopo validado. Em ST0B, a
altura do piso já tem 1.917 consultas reproduzidas bit a bit. O Y da
raiz inclui o ajuste de apoio medido depois da consulta e precisa ser
comparado no ponto de aplicação.

### Altura inicial e apoio na caminhada de Akira em ST0C

O checkpoint de inicialização da mesma caminhada gravou Y = 8,3360004425
na raiz. Essa é a altura inicial do SDL bit a bit. Antes da entrada, as
duas alturas selecionadas pelo apoio foram 8,3142185211 e 8,3577785492.
Com o peso registrado de 0,1499999911, o alvo do original foi
8,3207521439. O ajuste aplicado foi −0,0152482986 unidade.

O verificador reconstruiu 21 atualizações consecutivas, da entrada no
clipe `0x6f1` até a soltura. A altura final de cada atualização coincide
bit a bit com a amostra Maple. Durante esse pulso, o ajuste por atualização
variou de −0,0000200272 a +0,0000295639. A maior parte da diferença
vertical já estava presente antes do passo.

```powershell
$base = 'extract/analysis'
$support = "$base/st0c_akira_walk_support_v1"
python tools/flycast_capture.py --emulator "$base/normal-fight-akira-404/flycast.exe" `
    --hle-bios --arcade-trace --arcade-pad build/st0c-akira-walk-held.pad `
    --reference-frame 1090 --reference-ta-word 0xdeadbeef --reference-state-ta 945 `
    --reference-state-pc-series 0x0c0c7ea0:1:0:1 --reference-state-pc-series 0x0c0bf488:1:0:1 `
    --reference-state-pc-series 0x0c0c689e:1:0:1 --reference-state-pc-series 0x0c0c6dc8:1:0:1 `
    --reference-state-pc-series 0x0c0c6e52:1:0:1 --reference-state-pc-series 0x0c074816:1:0:1 `
    --reference-state-pc-series 0x0c07487a:1:0:1 --reference-write-range 0x0c1feff4 12 `
    --out $support --timeout 90
python tools/st0c_walk_support_audit.py $support build/physics-arcade-akira-current/sdl.csv `
    build/st0c-akira-support-audit.json
```
