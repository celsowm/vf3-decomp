# Plano de paridade da intro do VF3tb no SDL

## Objetivo

Portar o controle da abertura do Virtua Fighter 3tb Dreamcast MK-51001 V1.002 para C legível e executá-lo no `vf3sdl`. O controle da intro abrange a máquina de estados, os temporizadores, a preparação da demonstração e os pedidos de áudio feitos pela cena. O caminho publicado deve executar esse controle sem recorrer a adaptadores SH-4 gerados. Serviços compartilhados de boot, renderização e áudio serão identificados no mapa de chamadas com a implementação que cada um usa.

A referência é um boot real no Flycast com a mesma revisão do disco, configuração de vídeo fixa e entrada neutra. A paridade é medida no scanout RGB565, na ordem e duração dos eventos em campos de vídeo e nas amostras estéreo da AICA. O intervalo de validação vai da entrada do executável do jogo até o primeiro quadro 3D estável da demonstração.

## Ponto de partida

| Trecho | Medição atual |
| --- | --- |
| Fade do logo, contador 126 | O campo 268 do SDL e o frame TA 24 do Flycast têm os mesmos 352 bytes de comandos e os mesmos 524.288 bytes da textura. O scanout diverge em 167 de 304.640 pixels. |
| Entrada da demonstração, subestado 5 | O primeiro trecho de geometria tem 34 blocos TA idênticos. O primeiro campo 3D do SDL tem 23.360 blocos, ante 23.369 no frame TA 151 do Flycast. |
| Segundo quadro 3D | A imagem ao vivo do SDL coincide com a imagem produzida pelo nosso rasterizador ao receber os comandos e a VRAM do Flycast. Ambas divergem em 21.713 pixels do scanout de referência. |
| Cadência inicial da demonstração | As medianas dos primeiros 16 intervalos TA são 13.345.472 ciclos SH-4 no Flycast e 3.446.568 ciclos modelados no SDL. |
| Primeira música | O replay a partir do comando `0xa8` coincide por 6.229 amostras estéreo, incluindo 68 audíveis. Há divergências de um período de amostragem em alguns key-ons posteriores. |

Capturas, índices e comandos atuais em [Abertura no SDL](boot_sdl_intro.md).

## Etapas

### 1. Reescrever o controle da intro em C

Investigação inicial do despacho retail

| Endereço | Comportamento confirmado no executável |
| --- | --- |
| `0x0c0968d0` | Decrementa o contador em `0x0c29b870`, copia o próximo estado de `0x0c29b86e` para `0x0c29b86c`, escreve a máscara do estado e salta pelo índice na tabela `0x0c10baa8`. |
| `0x0c096d3c` | Entrada selecionada pelo estado 3. Copia o próximo subestado de `0x0c29b86f` para `0x0c29b86d`, escreve a máscara do subestado e salta pela tabela `0x0c10bbb8`. |

Os endereços foram conferidos com `python tools/sh4_linear.py 0x0c0968d0 0x0c0968f8` e `python tools/sh4_linear.py 0x0c096d3c 0x0c096d5e`. A tabela de estados foi conferida na RAM capturada em `extract/analysis/vf3_intro_bg_param_ref/reference_state.bin.0c064016`. Os subestados 3, 4 e 5 e seus dispatchers já estão identificados; falta fechar o inventário de callbacks executados e a implementação atendida por cada chamada durante a abertura completa.

O dispatcher principal (`0x0c0968d0`), a espera do logo (`0x0c096f70`), o início do demo no subestado 4 (`0x0c096f98`), o loop do subestado 5 (`0x0c097040`) e o helper de ativação (`0x0c09690a`) estão em `src/fight/scene_replay_flow.c` e são chamados pelo roteador. O dispatcher principal e o loop do subestado 5 reproduzem checkpoints do Flycast com igualdade dos 37 registradores e dos 16 MiB de RAM. A espera do logo também passa pelo ramo de contador zero, incluindo a chamada de prontidão. O helper de ativação reproduz a escrita e os registradores de saída.

O caminho do subestado 4 também entra em `0x0c0c61a8`, um dispatcher de registros de evento que era servido por código gerado. `src/fight/scene_event_dispatch.c` agora percorre a tabela retail em RAM, verifica o slot selecionado, encontra o terminador nulo e despacha o registro correspondente. Na captura `extract/analysis/intro_event_dispatch_pair/reference_state.bin.0c0c61aa.000000`, o argumento é 28, o segundo registro contém o tipo 28 e o dado `0x168`, e o ponteiro global de registro atual é zero. O modo `event-callback` de `vf3introdispatch` compara todos os 37 registradores e a pilha local na entrada do callback `0x0c0a7f5a`; o replay passa. As duas mutações do dispatcher também são detectadas. O callback `0x0c0a7f5a` agora está em C e passa no replay completo com dispositivos; `0x0c0409d2` e outros serviços filhos ainda estão gerados.

O subestado 4 agora é comparado até a entrada do serviço em `0x0c0c61a8`. Nesse checkpoint batem todos os registradores, a pilha local, o contexto de cena e o descritor apontado pela própria pilha. Não se compara a janela inteira nesse ponto: outras tarefas do jogo também atualizam RAM durante o intervalo de um campo. O replay isolado do serviço seguinte ainda não prova a rotina toda; sem o mapa de dispositivos, ele encontra a leitura fora da RAM em `0x1f00001c`, e o caminho posterior também entra em `0x0c0510b0`. O efeito total do serviço e a continuação do demo ainda precisam de execução com os dispositivos do tick nativo e comparação dos dados que esse caminho escreve.

### Correção do caminho do callback de evento


A captura `extract/analysis/intro_event_dispatch_pair/reference_state.bin.0c0a7f5c.000000` entra em `0x0c0a7f5a` com ID `0x168`. A meia-palavra retail em `0x0c0a7fa6` é `0x019a`; como `0x168 < 0x19a`, a abertura segue o ramo longo. O trace registra os dispatchers de objeto, enumerador e parser, as rotinas de flag e transferência, e o caminho de cache até `0x0c0510b0`. As notas anteriores de replay RAM-only e da divergência de registradores foram superadas pelo teste com tick nativo e GD-ROM real.

O callback `0x0c0a7f5a` agora está em C (`src/fight/scene_event_object_callback.c`). Ele preserva o limite de evento, a busca pela tabela em `0x0c1068ac`, os comandos 112–115, a transferência virtual e a repetição limitada pelo contador retail. O replay C contra a saída Flycast termina em `0x0c0c6206`, compara os 37 registradores e os 496 setores DMA, e passa com 201 chamadas GD, 1.028 leituras de dispositivo, 605 chamadas legíveis e zero OOB. A tradução gerada do mesmo callback também passa contra a captura. As mutações do limite do evento e da base da tabela são detectadas (2/2). Os serviços filhos ainda incluem adapters gerados, portanto a auditoria de zero-adapter e o port completo da intro continuam pendentes.

```powershell
$env:VF3_INTRO_GD_DISC = 'rom/vf3.gdi'
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_event_target_return_pair/reference_state.bin.0c0a7f5c.000000 `
    extract/analysis/intro_event_target_return_pair/reference_state.bin.0c0c6208.000000 `
    event-target-native
.\build\vf3introdispatch.exe `
    extract/analysis/intro_event_target_return_pair/reference_state.bin.0c0a7f5c.000000 `
    extract/analysis/intro_event_target_return_pair/reference_state.bin.0c0c6208.000000 `
    event-target-generated-native
python tools\mutate.py --port src\fight\scene_event_object_callback.c `
    --exe build\vf3introdispatch.exe `
    --mutations tests\scene_event_object_callback_mutations.json `
    --target vf3introdispatch --timeout 300 `
    --test-arg extract\analysis\intro_event_target_return_pair\reference_state.bin.0c0a7f5c.000000 `
    --test-arg extract\analysis\intro_event_target_return_pair\reference_state.bin.0c0c6208.000000 `
    --test-arg event-target-native
Remove-Item Env:VF3_INTRO_GD_DISC
```

O primeiro trampoline dessa cadeia, `0x0c035c60`, e o método de enumeração `0x0c03513a` já estão em C. A captura confirma `R4=0x0c0d74e0`, singleton `0x0c0ea284` e a chamada virtual em `object+56` para `0x0c04379c`. O modo `event-virtual-dispatch` compara os 37 registradores e os 16 MiB de RAM até a entrada do enumerador; a prova de mutação detectou 2/2 alterações. A cadeia continua contendo serviços filhos gerados, que serão portados a partir dos alvos realmente executados.

O dispatcher irmão `0x0c035bf2` usa o mesmo singleton, mas lê a tabela em `object+52`. Ele agora chama o mesmo helper C parametrizado por offset. No checkpoint Flycast `intro_scene_method_dispatch_pair/...0c035bf4.000000`, o slot contém `0x0c0350de`; C e adapter coincidem até o retorno em `0x0c035198`, incluindo RAM. Capturas posteriores do callback também observaram `0x0c035b32`, que usa `object+24`; o trampoline e o helper `0x0c034848` estão roteados para C, enquanto outros alvos possíveis desse slot ainda podem passar pelo adapter.

O método encontrado em `object+52`, `0x0c0350de`, agora inicializa o registro de cena em `src/fight/scene_object_initialize.c`. Os 32 pares capturados de entrada/saída concordam em registradores, no span escrito do objeto (`R4..R4+77`) e em toda a RAM entre C e tradução gerada. O checkpoint Flycast do sample 20 também traz uma mudança em `0x0c00e000`, endereço fora dos stores deste método e ausente na execução gerada; a origem dessa escrita não está atribuída a esta chamada. Por isso o gate compara o objeto completo com o Flycast e mantém a RAM total estrita entre C e adapter. O ramo ativo, o ponteiro de configuração e o deslocamento de 11 bits têm mutações próprias.

O enumerador `0x0c04379c` também tem port C em `src/fight/scene_object_enumerate.c`. Ele lê a contagem e chave do método `0x0c04360a`, varre registros de `0x2c` bytes e chama os parsers `0x0c04356e`/`0x0c043592`. O replay do checkpoint `intro_event_object_method_pair` passou com todos os 37 registradores e os 16 MiB de RAM iguais ao adapter gerado. A divergência inicial foi um argumento de chamada: o retail restaura `R4=R11` antes de cada parser, pois o parser avança R4 ao ler o registro. As mutações testam esse argumento e o stride. Os dois parsers também foram reescritos em C; o restante do callback de evento e os serviços dependentes ainda precisam ser fechados.

O método de cena `0x0c03513a`, selecionado pelo slot `object+56`, também está em C (`src/fight/scene_object_method_enumerate.c`). A captura de entrada do Flycast traz 36 snapshots completos; o 37º arquivo é truncado. `event-method-enumerate-native` executa cada snapshot pelo tick nativo duas vezes: forçando a raiz pelo router C e pelo adapter gerado correspondente. Ambos usam o mesmo mapa de hardware e os mesmos serviços filhos; os 36 casos passam com todos os 37 registradores, PC, contadores OOB e os 16 MiB de RAM iguais. O mirror preserva também o resultado de `MUL.L` em MACL, o stride de 80 bytes, o contador/flag dos objetos e o retorno pelo ramo ativo (R0 recebe o objeto no slot de branch delay). As mutações específicas ficam em `tests/scene_object_method_enumerate_mutations.json`. O slot `object+24` observado nesse callback chama `0x0c034848`, agora em C; o callback pai e os demais serviços ainda não foram completamente reescritos.

O callback também executa `0x0c0355ca` após essa enumeração. `src/fight/scene_object_flag_value.c` reproduz o accessor: objeto nulo ou flag de meia-palavra em `+72` zerada retorna 0; caso contrário copia o valor em `+12` para o ponteiro de saída e retorna 1. A captura `intro_scene_object_355ca_pair` fornece 38 snapshots completos. `event-object-355ca-native` força a raiz pelo router C e compara com o dono gerado `motion_adapter`, usando o tick nativo em ambos; todos os 38 passam em registradores, PC e RAM. As mutações de campo copiado e de retorno estão em `tests/scene_object_flag_value_mutations.json`.

O método seguinte, `0x0c0357bc`, também foi reescrito (`src/fight/scene_object_transfer.c`). Ele valida o objeto e o alinhamento do buffer, calcula a janela disponível, chama o método virtual em `object[0]+20` com o offset inicial no delay slot do `jsr` e atualiza os campos de estado e comprimento. Na captura Flycast `intro_scene_object_357bc_pair`, os 32 checkpoints de entrada passam pelo router C e pelo dono `motion_adapter` com igualdade dos 37 registradores, PC, OOB e 16 MiB de RAM. As duas mutações cobrem o argumento do `jsr` e a flag de ativação. A chamada virtual interna `0x0c0431da`, o resolvedor `0x0c04308c` e os dois workers de cache usados pela abertura também estão em C.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c0a7f5a:1:0:0 `
    --reference-state-pc-series 0x0c0357bc:1:0:0 `
    --reference-state-pc-series 0x0c0a7ff6:1:0:0 `
    --reference-title --timeout 120 --out extract/analysis/intro_scene_object_357bc_pair
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_scene_object_357bc_pair/reference_state.bin.0c0357be.000000 `
    unused event-object-357bc-native
python tools.mutate.py --port src/fight/scene_object_transfer.c `
    --exe build/vf3introdispatch.exe `
    --mutations tests/scene_object_transfer_mutations.json `
    --target vf3introdispatch --timeout 300 `
    --test-arg extract/analysis/intro_scene_object_357bc_pair/reference_state.bin.0c0357be.000000 `
    --test-arg unused --test-arg event-object-357bc-native
```

O alvo virtual `0x0c0431da` está em C (`src/fight/scene_object_buffer_prepare.c`). Ele monta o descritor temporário de 16 bytes, seleciona o método 16/17 pelo estado de entrada, chama o resolvedor `0x0c04308c` e direciona o buffer às rotinas de invalidação `0x0c050e8a`/`0x0c050c60` conforme o alinhamento e a região. O resolvedor também está em C (`src/fight/scene_dispatch_vector.c`): zera `R6/R7`, lê o vetor retail em `0x8c0000bc` e despacha o endereço lido, sem fixar o destino. Na captura `intro_scene_object_431da_pair`, os 32 checkpoints passam no diferencial C versus `next_adapter` com igualdade dos 37 registradores, PC, OOB e toda a RAM; a mutação do endereço do vetor é detectada. Ambas as rotinas de invalidação usadas por esse método agora têm ports C.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c0a7f5a:1:0:0 `
    --reference-state-pc-series 0x0c0431da:1:0:0 `
    --reference-state-pc-series 0x0c035834:1:0:0 `
    --reference-title --timeout 120 --out extract/analysis/intro_scene_object_431da_pair
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_scene_object_431da_pair/reference_state.bin.0c0431dc.000000 `
    unused event-object-431da-native
python tools.mutate.py --port src/fight/scene_object_buffer_prepare.c `
    --exe build/vf3introdispatch.exe `
    --mutations tests/scene_object_buffer_prepare_mutations.json `
    --target vf3introdispatch --timeout 300 `
    --test-arg extract/analysis/intro_scene_object_431da_pair/reference_state.bin.0c0431dc.000000 `
    --test-arg unused --test-arg event-object-431da-native
.\build\vf3introdispatch.exe `
    extract/analysis/intro_scene_object_431da_pair/reference_state.bin.0c0431dc.000000 `
    unused event-object-431da-native
python tools.mutate.py --port src/fight/scene_dispatch_vector.c `
    --exe build/vf3introdispatch.exe `
    --mutations tests/scene_dispatch_vector_mutations.json `
    --target vf3introdispatch --timeout 300 `
    --test-arg extract/analysis/intro_scene_object_431da_pair/reference_state.bin.0c0431dc.000000 `
    --test-arg unused --test-arg event-object-431da-native
```

O wrapper de invalidação `0x0c050e8a`, os workers de faixa `0x0c050ee6`/`0x0c050c60` e o epílogo comum `0x0c0510b0` agora têm ports C em `src/fight/cache_line_invalidate.c` e `src/fight/cache_range_maintenance.c`. O wrapper salva os argumentos na frame de 36 bytes, verifica tamanho, calcula a faixa de cache de 32 bytes e usa os tail-calls definidos pelo executável. Os workers seguem os scans de tags, os limites e o restauro do SR. A máquina host mantém memória coerente; por isso `OC.BP`/`OC.BI` não precisam alterar estado de cache no host, enquanto as leituras das tags passam pelo mapa de dispositivos. Os 32 checkpoints do worker `0x0c050ee6`, os 37 do `0x0c050c60` e os 32 do wrapper passam contra os adapters. As mutações da máscara de SR, do cálculo do fim, do limite de `0x30000` e do stride de 32 bytes são detectadas. O replay integral do callback com GD-ROM também mantém os 37 registradores finais e o payload DMA iguais ao Flycast: 201 chamadas GD, 1.028 leituras de dispositivo, 605 chamadas C legíveis e zero OOB. Outros workers de cache fora desse caminho permanecem em aberto.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c0a7f5a:1:0:0 `
    --reference-state-pc-series 0x0c050e8a:1:0:0 `
    --reference-state-pc-series 0x0c050ee6:1:0:0 `
    --reference-state-pc-series 0x0c0510b0:1:0:0 `
    --reference-title --timeout 120 --out extract/analysis/intro_scene_cache_method_pair
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_scene_cache_method_pair/reference_state.bin.0c050e8c.000000 `
    unused event-cache-050e8a-native
python tools.mutate.py --port src/fight/cache_line_invalidate.c `
    --exe build/vf3introdispatch.exe `
    --mutations tests/cache_line_invalidate_mutations.json `
    --target vf3introdispatch --timeout 300 `
    --test-arg extract/analysis/intro_scene_cache_method_pair/reference_state.bin.0c050e8c.000000 `
    --test-arg unused --test-arg event-cache-050e8a-native
.\build\vf3introdispatch.exe `
    extract/analysis/intro_scene_cache_method_pair/reference_state.bin.0c0510b2.000000 `
    unused event-cache-0510b0-native
python tools.mutate.py --port src/fight/cache_line_invalidate.c `
    --exe build/vf3introdispatch.exe `
    --mutations tests/cache_frame_epilogue_mutations.json `
    --target vf3introdispatch --timeout 300 `
    --test-arg extract/analysis/intro_scene_cache_method_pair/reference_state.bin.0c0510b2.000000 `
    --test-arg unused --test-arg event-cache-0510b0-native
```

O worker `0x0c050ee6` é testado sobre os mesmos snapshots, comparando C e adapter em todos os registradores e na RAM:

```powershell
.\build\vf3introdispatch.exe `
    extract/analysis/intro_scene_cache_method_pair/reference_state.bin.0c050ee8.000000 `
    unused event-cache-050ee6-native
python tools.mutate.py --port src/fight/cache_range_maintenance.c `
    --exe build/vf3introdispatch.exe `
    --mutations tests/cache_range_maintenance_mutations.json `
    --target vf3introdispatch --timeout 300 `
    --test-arg extract/analysis/intro_scene_cache_method_pair/reference_state.bin.0c050ee8.000000 `
    --test-arg unused --test-arg event-cache-050ee6-native
```

O `0x0c050c60` também ocorre no percurso observado; a série abaixo captura os ramos de invalidação por linha e por faixa grande:

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c0a7f5a:1:0:0 `
    --reference-state-pc-series 0x0c050c60:1:0:0 `
    --reference-title --timeout 120 --out extract/analysis/intro_scene_cache_writeback_pair
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_scene_cache_writeback_pair/reference_state.bin.0c050c62.000000 `
    unused event-cache-050c60-native
python tools.mutate.py --port src/fight/cache_range_maintenance.c `
    --exe build/vf3introdispatch.exe `
    --mutations tests/cache_range_writeback_mutations.json `
    --target vf3introdispatch --timeout 300 `
    --test-arg extract/analysis/intro_scene_cache_writeback_pair/reference_state.bin.0c050c62.000000 `
    --test-arg unused --test-arg event-cache-050c60-native
```

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c0a7f5a:1:0:0 `
    --reference-state-pc-series 0x0c0355ca:1:0:0 `
    --reference-title --timeout 120 --out extract/analysis/intro_scene_object_355ca_pair
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_scene_object_355ca_pair/reference_state.bin.0c0355cc.000000 `
    unused event-object-355ca-native
python tools.mutate.py --port src/fight/scene_object_flag_value.c `
    --exe build/vf3introdispatch.exe `
    --mutations tests/scene_object_flag_value_mutations.json `
    --target vf3introdispatch --timeout 300 `
    --test-arg extract/analysis/intro_scene_object_355ca_pair/reference_state.bin.0c0355cc.000000 `
    --test-arg unused --test-arg event-object-355ca-native
```

Reprodução da captura e dos gates:

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c0a7f5a:1:0:0 `
    --reference-state-pc-series 0x0c03513a:1:0:0 `
    --reference-title --timeout 120 --out extract/analysis/intro_scene_object_method_pair
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_scene_object_method_pair/reference_state.bin.0c03513c.000000 `
    unused event-method-enumerate-native
python tools/mutate.py --port src/fight/scene_object_method_enumerate.c `
    --exe build/vf3introdispatch.exe `
    --mutations tests/scene_object_method_enumerate_mutations.json `
    --target vf3introdispatch --timeout 300 `
    --test-arg extract/analysis/intro_scene_object_method_pair/reference_state.bin.0c03513c.000000 `
    --test-arg unused --test-arg event-method-enumerate-native
```

Os parsers `0x0c043592` e `0x0c04356e` foram reescritos em `src/fight/scene_object_string_match.c`. O primeiro compara strings ASCII sem distinção de caixa; o segundo exige igualdade de bytes. Ambos preservam os registradores temporários, flags e ponteiros observáveis. A captura `intro_event_parser_child_pair` tem 116 checkpoints de entrada e 115 saídas completas; o último arquivo de saída está vazio porque a captura terminou durante aquela chamada. `event-parser-scan` compara as 115 saídas do parser `0x0c043592` contra o adapter gerado e o Flycast, incluindo registradores e RAM, e exercita as duas rotinas em dez casos sintéticos, cobrindo caixa, mismatch e strings vazias. A captura da intro não alcançou `0x0c04356e`; a prova dessa variante vem do adapter gerado e dos casos sintéticos, não de uma chamada observada no jogo.

```powershell
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_event_dispatch_pair/reference_state.bin.0c0a7f5c.000000 `
    extract/analysis/intro_event_dispatch_pair/reference_state.bin.0c0a7f5c.000000 `
    event-target-trace
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c0a7f5a:1:0:0 `
    --reference-state-pc-series 0x0c0c6206:1:0:0 `
    --reference-title --timeout 60 --out extract/analysis/intro_event_target_return_pair
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c0c61a8:1:0:0 `
    --reference-state-pc-series 0x0c0a7f5a:1:0:0 `
    --reference-state-pc-series 0x0c035c60:1:0:0 `
    --reference-title --timeout 120 --out extract/analysis/intro_event_callback_layer_pair
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_event_callback_layer_pair/reference_state.bin.0c035c62.000000 `
    extract/analysis/intro_event_callback_layer_pair/reference_state.bin.0c035c62.000000 `
    event-virtual-dispatch
python tools/mutate.py --port src/fight/scene_object_dispatch.c `
    --exe build/vf3introdispatch.exe `
    --mutations tests/scene_object_dispatch_mutations.json `
    --target vf3introdispatch `
    --test-arg extract/analysis/intro_event_callback_layer_pair/reference_state.bin.0c035c62.000000 `
    --test-arg extract/analysis/intro_event_callback_layer_pair/reference_state.bin.0c035c62.000000 `
    --test-arg event-virtual-dispatch
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c0a7f5a:1:0:0 `
    --reference-state-pc-series 0x0c043592:1:0:0 `
    --reference-state-pc-series 0x0c0437ee:1:0:0 `
    --reference-title --timeout 120 --out extract/analysis/intro_event_parser_child_pair
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_event_parser_child_pair/reference_state.bin.0c043594.000000 `
    extract/analysis/intro_event_parser_child_pair/reference_state.bin.0c0437f0.000000 `
    event-parser-scan
python tools/mutate.py --port src/fight/scene_object_string_match.c `
    --exe build/vf3introdispatch.exe `
    --mutations tests/scene_object_string_match_mutations.json `
    --target vf3introdispatch --timeout 300 `
    --test-arg extract/analysis/intro_event_parser_child_pair/reference_state.bin.0c043594.000000 `
    --test-arg extract/analysis/intro_event_parser_child_pair/reference_state.bin.0c0437f0.000000 `
    --test-arg event-parser-scan
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_event_object_method_pair/reference_state.bin.0c04379e.000000 `
    extract/analysis/intro_event_object_method_pair/reference_state.bin.0c04379e.000000 `
    event-object-enumerate
python tools/mutate.py --port src/fight/scene_object_enumerate.c `
    --exe build/vf3introdispatch.exe `
    --mutations tests/scene_object_enumerate_mutations.json `
    --target vf3introdispatch `
    --test-arg extract/analysis/intro_event_object_method_pair/reference_state.bin.0c04379e.000000 `
    --test-arg extract/analysis/intro_event_object_method_pair/reference_state.bin.0c04379e.000000 `
    --test-arg event-object-enumerate
python tools.flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c0a7f5a:1:0:0 `
    --reference-state-pc-series 0x0c035bf2:1:0:0 `
    --reference-title --timeout 120 --out extract/analysis/intro_scene_method_dispatch_pair
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_scene_method_dispatch_pair/reference_state.bin.0c035bf4.000000 `
    extract/analysis/intro_scene_method_dispatch_pair/reference_state.bin.0c035bf4.000000 `
    event-method52-dispatch
python tools.flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c0a7f5a:1:0:0 `
    --reference-state-pc-series 0x0c035bf2:1:0:0 `
    --reference-state-pc-series 0x0c0350de:1:0:0 `
    --reference-state-pc-series 0x0c035198:1:0:0 `
    --reference-title --timeout 120 --out extract/analysis/intro_scene_method_body_pair
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_scene_method_body_pair/reference_state.bin.0c0350e0.000000 `
    extract/analysis/intro_scene_method_body_pair/reference_state.bin.0c03519a.000000 `
    event-method-init-scan
python tools.mutate.py --port src/fight/scene_object_initialize.c `
    --exe build/vf3introdispatch.exe `
    --mutations tests/scene_object_initialize_mutations.json `
    --target vf3introdispatch --timeout 120 `
    --test-arg extract/analysis/intro_scene_method_body_pair/reference_state.bin.0c0350e0.000000 `
    --test-arg extract/analysis/intro_scene_method_body_pair/reference_state.bin.0c03519a.000000 `
    --test-arg event-method-init-scan
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_event_target_return_pair/reference_state.bin.0c0a7f5c.000000 `
    extract/analysis/intro_event_target_return_pair/reference_state.bin.0c0c6208.000000 `
    event-target-native
```

O replay isolado do subestado 4 ainda não prova a rotina toda: ela alcança serviços com leituras de hardware, enquanto o teste de snapshot só oferece a janela de RAM. Ao continuar esse replay sem o mapa de dispositivos, o primeiro acesso fora da RAM é `0x1f00001c`; o caminho posterior também entra em `0x0c0510b0`. A captura de fronteira termina em `0x0c09690a` para comparar a rotina de controle antes do próximo serviço. A validação de todo o subestado, inclusive o efeito do serviço, requer executar com o modelo de dispositivos do tick nativo e comparar os intervalos de RAM escritos por esse caminho.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 24 --reference-state-ta 21 `
    --reference-state-pc 0x0c0968d0 --reference-state-pc 0x0c096d3c `
    --reference-title --timeout 16 --out extract/analysis/intro_dispatch_pair
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 24 --reference-state-ta 21 `
    --reference-state-pc 0x0c096f70 --reference-state-pc 0x0c096d5e `
    --reference-title --timeout 15 --out extract/analysis/intro_logo_wait_pair
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc 0x0c096f98 --reference-state-pc 0x0c09690a `
    --reference-title --timeout 60 --out extract/analysis/intro_substate4_same_interval
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc 0x0c096f70 --reference-state-pc 0x0c096d5e `
    --reference-title --timeout 60 --out extract/analysis/intro_logo_zero_pair
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc 0x0c096f98 --reference-state-pc 0x0c0c61a8 `
    --reference-title --timeout 60 --out extract/analysis/intro_substate4_service3_pair
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 152 --reference-state-ta 150 `
    --reference-state-pc 0x0c097040 --reference-state-pc 0x0c096d5e `
    --reference-title --timeout 60 --out extract/analysis/intro_substate5_pair
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc 0x0c09690a --reference-state-pc 0x0c096fb4 `
    --reference-title --timeout 60 --out extract/analysis/intro_actor_activate_pair
cmake --build build --target vf3introdispatch vf3sdl
.\build\vf3introdispatch.exe extract/analysis/intro_dispatch_pair/reference_state.bin.0c0968d2 `
    extract/analysis/intro_dispatch_pair/reference_state.bin.0c096d3e dispatch
.\build\vf3introdispatch.exe extract/analysis/intro_logo_wait_pair/reference_state.bin.0c096f72 `
    extract/analysis/intro_logo_wait_pair/reference_state.bin.0c096d60 logo
.\build\vf3introdispatch.exe extract/analysis/intro_logo_zero_pair/reference_state.bin.0c096f72 `
    extract/analysis/intro_logo_zero_pair/reference_state.bin.0c096d60 logo
.\build\vf3introdispatch.exe extract/analysis/intro_substate4_service3_pair/reference_state.bin.0c096f9a `
    extract/analysis/intro_substate4_service3_pair/reference_state.bin.0c0c61aa substate4-boundary
.\build\vf3introdispatch.exe extract/analysis/intro_substate5_pair/reference_state.bin.0c097042 `
    extract/analysis/intro_substate5_pair/reference_state.bin.0c096d60 substate5
.\build\vf3introdispatch.exe extract/analysis/intro_actor_activate_pair/reference_state.bin.0c09690c `
    extract/analysis/intro_actor_activate_pair/reference_state.bin.0c096fb6 latch
```

- Começar no dispatcher `0x0c0968d0` e no contexto `0x0c29b864`. Registrar o estado, o próximo estado, o subestado, o contador e os destinos alcançados durante o boot. Seguir os escritores desse contexto até as rotinas que comandam o logo, a transição para o título e a entrada na demonstração.
- Para cada rotina de controle, registrar o endereço original, os campos lidos e escritos, as condições de transição e as chamadas a serviços. Capturar entradas e saídas no Flycast. Incluir os limites de contador observados, a entrada neutra e os caminhos de interrupção da intro por input que a lógica original oferecer.
- Portar primeiro o despacho e os temporizadores das cenas. Em seguida, portar o início das transições, a preparação da demonstração e o envio dos comandos de áudio. Reusar os ports C e serviços existentes quando o contrato já estiver comprovado. Validar cada rotina em replay curto e ligá-la à entrada normal do SDL.
- Instrumentar o despacho para falhar se uma rotina de controle da intro cair em um adaptador gerado. O relatório deve indicar o endereço, o estado da cena e a implementação atendida. A classificação das chamadas parte do mapa obtido da execução, incluindo auxiliares indiretos e destinos alcançados durante transições.
- **Aceite.** O replay de cada transição reproduz o estado e os efeitos observáveis do original. A intro executa pelo caminho normal do SDL e a auditoria registra zero chamadas a adaptadores gerados na lógica que a controla.

### 2. Montar um replay rápido de vídeo

- Fixar a revisão e as opções do Flycast no manifesto da captura. Marcar cada caso pelo estado da intro, pelo contador da cena e pelos números do campo e da lista TA.
- Capturar o fade no contador 126, a entrada da demonstração e o primeiro quadro 3D estável. Para cada caso, associar os comandos TA ao `STARTRENDER`, ao estado de VRAM e dos registradores usados nesse render e ao buffer lido no scanout. Registrar `PARAM_BASE`, `FB_W_SOF1` e `FB_R_SOF1/2` para conferir a troca de bancos.
- Reusar `flycast_capture.py`, `ta_split.py`, `vf3pvr` e os comparadores existentes. Colocar o comando que roda os casos em `tools/`. Manter as capturas locais em `extract/analysis/`.
- **Aceite.** Um único comando roda os três casos em segundos após a captura inicial, reproduz os números de partida e acusa um frame fora de fase ou um arquivo incompleto.

### 3. Isolar as diferenças de imagem no PVR

- Começar pelo segundo quadro 3D, em que o replay já reproduz a divergência do SDL. Comparar a renderização pelo mesmo conjunto de comandos, registradores e VRAM.
- Medir separadamente a contribuição dos volumes de sombra e da ordem de composição com controles no Flycast. No fade do logo, medir as diferenças restantes na filtragem e na quantização RGB565. Usar o comportamento observado para escolher a próxima alteração.
- Verificar os três casos após cada mudança. Para qualquer diferença de geometria restante, primeiro localizar o comando TA divergente e o PC que o produz. Conferir pose e câmera no estado de origem antes de alterar o port.
- **Aceite.** Os três replays apresentam zero pixels divergentes e os trechos TA usados para validar uma correção de geometria coincidem byte a byte com a referência.

### 4. Recuperar a cadência da abertura

- Registrar os ciclos e os campos nos eventos de VBlank, `TA_LIST_INIT`, `STARTRENDER`, fim de renderização e avanço da cena. Alinhar os logs por transição e por buffer apresentado, a partir do mesmo ponto da execução do jogo.
- Localizar o primeiro evento que adianta a demonstração no SDL. Conferir a ordem das interrupções, a conclusão do render e os ciclos debitados ao executar os ports C nos caminhos observados.
- **Aceite.** As transições ocorrem nos mesmos campos relativos, cada imagem fica em exibição pelo mesmo número de campos e a demonstração avança com a mesma cadência da referência.

### 5. Sincronizar a música e validar o boot completo

- Usar o comando `0xa8` como âncora do replay de áudio. Comparar ciclos de key-on e posições das amostras. Rastrear a primeira divergência até o firmware, o relógio da AICA ou o mixer antes de alterar o runtime.
- Validar a faixa estéreo inteira da abertura em 44,1 kHz e conferir a posição da primeira amostra audível em relação à transição visual correspondente.
- Rodar um boot neutro completo pelo executável SDL e um boot de referência com a configuração do manifesto. Comparar o scanout campo a campo desde a entrada do jogo até o primeiro quadro 3D estável, incluindo os campos em que o mesmo buffer continua em exibição. Comparar o PCM alinhado no mesmo intervalo.
- **Aceite.** A sequência de campos tem zero pixels divergentes, o PCM coincide amostra a amostra e os testes de TA, PVR, eventos de vídeo e AICA passam. A auditoria do boot confirma que o controle da intro foi executado em C legível. Publicar os commits validados com as medições e os comandos para reproduzi-las.

### Dispatcher de método no slot 24

O trampoline `0x0c035b32` tem o mesmo corpo do dispatcher de método: o disassembly retail salva `R14`, lê o singleton em `0x0c035d60`, retorna zero se nulo ou salta pela função em `object+24`. Ele usa o helper C existente com offset 24. O replay sintético do dispatcher foi complementado pela captura do callback: o Flycast chega ao slot e chama `0x0c034848`, cuja implementação C também passou nos checkpoints de entrada capturados. O callback pai agora está em C; alvos alternativos desse slot e serviços filhos ainda estão em aberto.

## Atualização do callback (2026-12-06)

Uma nova execução do callback `0x0c0a7f5a` com o GD-ROM real conectado elimina a divergência anterior de registradores: os 37 registradores no retorno `0x0c0c6206` coincidem com o Flycast. Os 496 setores requisitados (FAD `0x84f62`, destino `0x0caae800`) também coincidem byte a byte. O modo `event-target-native` valida o port C; `event-target-generated-native` força o dono `c82_adapter` como controle independente. Ambos passam com `VF3_INTRO_GD_DISC=rom/vf3.gdi`. A RAM inteira entre checkpoints inclui tarefas paralelas e não é critério para essa comparação; os serviços filhos ainda usam adapters gerados.

O helper chamado pelo slot 24, `0x0c034848`, agora tem port em `src/fight/scene_object_current_set.c`: ele lê o singleton em `0x0c0ea2ec`, grava `R4` em `singleton+28` e retorna `R0=1`, conforme as quatro instruções retail. A captura `intro_scene_current_set_pair` contém 44 entradas; C e adapter gerado coincidem em todos os registradores e nos 16 MiB de RAM. As mutações do endereço de store e do valor de retorno foram detectadas (2/2). O dispatcher `0x0c035b32` agora pode resolver esse alvo sem adapter gerado.

O hash de nome chamado durante a enumeração de objetos, `0x0c04360a`, agora também está em C (`src/fight/scene_object_string_hash.c`). Ele soma os bytes ASCII após dobrar `a`–`z` para maiúsculas, aplica a semente retail `0xda` e retorna o byte baixo da soma deslocada por dois bits. Na captura `intro_scene_string_hash_pair`, os 37 checkpoints passam contra o adapter gerado, com igualdade de registradores, PC e RAM. As mutações da semente e do deslocamento foram detectadas (2/2). A captura cobre os nomes encontrados nessa execução; serviços filhos do callback e a auditoria de zero-adapter ainda estão pendentes.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c0a7f5a:1:0:0 `
    --reference-state-pc-series 0x0c04360a:1:0:0 `
    --reference-title --timeout 120 --out extract/analysis/intro_scene_string_hash_pair
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_scene_string_hash_pair/reference_state.bin.0c04360c.000000 `
    unused event-string-hash-native
python tools/mutate.py --port src/fight/scene_object_string_hash.c `
    --exe build/vf3introdispatch.exe `
    --mutations tests/scene_object_string_hash_mutations.json `
    --target vf3introdispatch --timeout 300 `
    --test-arg extract/analysis/intro_scene_string_hash_pair/reference_state.bin.0c04360c.000000 `
    --test-arg unused --test-arg event-string-hash-native
```

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c034848:1:0:0 `
    --reference-title --timeout 120 --out extract/analysis/intro_scene_current_set_pair
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_scene_current_set_pair/reference_state.bin.0c03484a.000000 `
    unused event-current-set
```

## Ordem de trabalho

A primeira entrega é o mapa de chamadas da intro e a primeira transição executada em C pelo SDL, com replay contra o Flycast. Usar os replays curtos de rotina durante a reescrita e rodar os três casos de vídeo ao integrar as correções do PVR. Reservar o boot completo para validar cada etapa. Quando faltar evidência, registrar o evento, registrador ou comando necessário e manter o comportamento em investigação identificado como prévia.

## FIlhos do callback em C (2026-12-07)

O ultimo filho direto do callback `0x0c0a7f5a` que ainda usava adapter gerado, `0x0c096864` (wrapper de ajuste de SR que salta por cauda para uma operacao de matriz), foi portado para C legivel: `src/fight/scene_sr_tail.c`, registrado em `matrix_family.c` como `vf3_scene_priv_tail_c`. Prova: replay diferencial contra a traducao gerada retida (`tests/scene_sr_tail_replay.c`, `vf3scenesrtail`) e gate de mutacao 8/8 (`tests/scene_sr_tail_mutations.json`). Com isso todos os filhos diretos do callback sao C legivel. docs/re/scene_sr_tail.md registra a leitura. A auditoria de zero-adapter do caminho inteiro e o port dos netos ainda estao pendentes (dependem de capturas do Flycast instrumentado para os servicos mais profundos).
