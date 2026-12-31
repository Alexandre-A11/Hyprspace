# Configuração

[English](../en/configuration.md) · [Português (Brasil)](../pt-BR/configuration.md) · [README](../../README.pt-BR.md)

As opções pertencem a `plugin.overview`. Todas podem ser definidas na configuração Lua do Hyprland. O [Horizon Studio](studio.md) edita 79 delas com prévia.

```lua
hl.config({plugin = {overview = {
    panelHeight = 280,
    workspaceRounding = 12,
    openOnDrag = true,
    disableBlur = true,
}}})
hl.bind("SUPER + TAB", function()
    hl.plugin.overview.toggle("all")
end)
```

## Como ler as tabelas

- Os padrões vêm do código do plugin e não são um perfil recomendado.
- **Faixa** é o que o Studio aceita. O plugin pode aceitar mais.
- Opções `Bool` são guardadas como `0` ou `1`.
- Cores usam `#RRGGBBAA`, com a transparência no final, como a configuração Lua espera.
- Opacidades e escalas vão de `0` a `1` no arquivo. O Studio as mostra em porcentagem.
- Velocidades de animação em décimos de segundo seguem o Hyprland. O Studio as mostra em milissegundos.

### Aparência

| Opção | Tipo | Padrão | Faixa | Descrição |
|---|---|---|---|---|
| `panelColor` | Color | `#00000000` |  | **Cor do painel.** Fundo da faixa. |
| `panelBorderColor` | Color | `#00000000` |  | **Cor da borda do painel.** Linha entre a faixa e a área de trabalho. |
| `panelBorderWidth` | Int | `2` | 0 a 1000 | **Borda do painel.** Espessura da linha entre a faixa e a área de trabalho. Pixels. |
| `panelRounding` | Int | `0` | 0 a 128 | **Cantos do painel.** Arredonda os cantos da faixa. Pixels. |
| `panelOpacity` | Float | `1.0` | 0 a 1 | **Opacidade do painel.** Valores menores deixam a área de trabalho aparecer através da faixa. |
| `workspaceActiveBackground` | Color | `#0000003f` |  | **Fundo da área ativa.** Aparece atrás das janelas da área atual. |
| `workspaceInactiveBackground` | Color | `#0000007f` |  | **Fundo das outras áreas.** Aparece atrás das janelas das demais áreas. |
| `workspaceRounding` | Int | `12` | 0 a 128 | **Cantos das áreas.** Arredonda os cantos das miniaturas. Pixels. |
| `windowRounding` | Int | `6` | 0 a 128 | **Cantos das janelas.** Arredonda as janelas dentro das miniaturas. Pixels. |
| `workspaceHoverBackground` | Color | `#00000000` |  | **Fundo sob o ponteiro.** Aparece atrás das janelas da área sob o ponteiro. |
| `workspaceWallpaperOpacity` | Float | `1.0` | 0 a 1 | **Opacidade do papel de parede.** Opacidade do papel de parede dentro das miniaturas. |
| `workspaceWindowOpacity` | Float | `1.0` | 0 a 1 | **Opacidade das janelas.** Deixa o papel de parede aparecer através das janelas nas miniaturas. |
| `workspaceActiveOverlay` | Color | `#00000000` |  | **Tom sobre a área ativa.** Cor aplicada por cima da área atual. |
| `workspaceInactiveOverlay` | Color | `#00000000` |  | **Tom sobre as outras áreas.** Cor aplicada por cima das demais áreas. |
| `workspaceHoverOverlay` | Color | `#00000000` |  | **Tom sob o ponteiro.** Cor aplicada por cima da área sob o ponteiro. |
| `workspaceActiveBorder` | Color | `#ffffff3f` |  | **Cor da borda ativa.** Contorno da área atual. |
| `workspaceInactiveBorder` | Color | `#ffffff00` |  | **Cor das outras bordas.** Contorno das demais áreas. |
| `workspaceBorderSize` | Int | `1` | 0 a 1000 | **Borda geral.** Usada pelas bordas da área ativa e das outras quando estão no automático. Pixels. |
| `workspaceActiveBorderSize` | Int | `-1` | -1 a 1000 | **Borda da área ativa.** Espessura ao redor da área atual. Pixels. `-1`: automático. |
| `workspaceInactiveBorderSize` | Int | `-1` | -1 a 1000 | **Borda das outras áreas.** Espessura ao redor das demais áreas. Pixels. `-1`: automático. |
| `workspaceHoverBorderSize` | Int | `3` | 0 a 64 | **Borda sob o ponteiro.** Espessura ao redor da área sob o ponteiro. Pixels. |
| `workspaceHoverBorder` | Color | `#ffffffff` |  | **Cor da borda sob o ponteiro.** Contorno da área sob o ponteiro. |
| `workspaceLabelMode` | Int | `0` | 0 a 3 | **Rótulo.** O que identifica cada área. `0` Oculto, `1` Número, `2` Nome, `3` Número e nome. |
| `workspaceLabelPosition` | Int | `2` | 0 a 2 | **Posição do rótulo.** Onde o rótulo aparece. `0` Acima, `1` Dentro, `2` Abaixo. |
| `workspaceLabelFontSize` | Int | `14` | 8 a 48 | **Tamanho do rótulo.** Tamanho do texto do rótulo. Pixels. |
| `workspaceLabelFontFamily` | String | `""` |  | **Fonte do rótulo.** Família da fonte. Vazio usa a fonte padrão. |
| `workspaceLabelColor` | Color | `#ffffffff` |  | **Cor do rótulo.** Cor do texto das demais áreas. |
| `workspaceLabelActiveColor` | Color | `#ffffffff` |  | **Cor do rótulo ativo.** Cor do texto da área atual. |
| `workspaceLabelHoverColor` | Color | `#ffffffff` |  | **Cor do rótulo sob o ponteiro.** Cor do texto da área sob o ponteiro. |
| `workspaceLabelBackground` | Color | `#00000000` |  | **Fundo do rótulo.** Cor atrás do texto do rótulo. |
| `workspaceLabelPadding` | Int | `4` | 0 a 24 | **Folga do rótulo.** Espaço entre o texto e a borda do seu fundo. Pixels. |
| `workspaceLabelRounding` | Int | `6` | 0 a 128 | **Cantos do rótulo.** Arredonda o fundo do rótulo. Pixels. |

### Layout

| Opção | Tipo | Padrão | Faixa | Descrição |
|---|---|---|---|---|
| `panelHeight` | Int | `250` | 1 a 10000 | **Altura do painel.** Tamanho da faixa de miniaturas. Elas crescem junto. Pixels. |
| `workspaceHeight` | Int | `-1` | -1 a 10000 | **Altura das miniaturas.** No automático, ocupa o painel. Um valor maior é limitado ao espaço disponível. Pixels. `-1`: automático. |
| `adaptiveHeight` | Bool | `0` | 0 / 1 | **Altura adaptável.** Prevista: ajustar sozinha a altura do painel. Registrada, mas não implementada. |
| `centerAligned` | Bool | `1` | 0 / 1 | **Centralizar as miniaturas.** Desativado, elas começam pela esquerda. |
| `onBottom` | Bool | `0` | 0 / 1 | **Painel embaixo.** Mostra a faixa na parte inferior da tela. |
| `workspaceMargin` | Int | `12` | 0 a 1000 | **Margem geral.** Usada por todos os espaçamentos deixados no automático. Pixels. |
| `panelPaddingX` | Int | `-1` | -1 a 1000 | **Margem lateral.** Espaço nas pontas esquerda e direita da faixa. Pixels. `-1`: igual à margem. |
| `panelPaddingY` | Int | `-1` | -1 a 1000 | **Margem vertical.** Espaço acima e abaixo das miniaturas. Pixels. `-1`: igual à margem. |
| `workspaceGap` | Int | `-1` | -1 a 1000 | **Espaço entre áreas.** Distância entre miniaturas vizinhas. Pixels. `-1`: igual à margem. |
| `overrideGaps` | Bool | `1` | 0 / 1 | **Espaços diferentes com a visão aberta.** Usa os dois valores abaixo enquanto a visão geral está aberta. Somente leitura no Studio. |
| `gapsIn` | Int | `20` | 0 a 1000 | **Espaço entre janelas.** Enquanto a visão geral está aberta. Pixels. Somente leitura no Studio. |
| `gapsOut` | Int | `60` | 0 a 1000 | **Espaço até as bordas da tela.** Enquanto a visão geral está aberta. Pixels. Somente leitura no Studio. |

### Áreas de trabalho

| Opção | Tipo | Padrão | Faixa | Descrição |
|---|---|---|---|---|
| `showNewWorkspace` | Bool | `1` | 0 / 1 | **Acrescentar uma área livre.** Soma uma área vazia no final, além das que o Hyprland já mantém. Se você já vê uma livre, deixe desativado. |
| `showEmptyWorkspace` | Bool | `1` | 0 / 1 | **Mostrar áreas vazias.** Preenche os números que faltam com áreas vazias. |
| `showSpecialWorkspace` | Bool | `0` | 0 / 1 | **Mostrar a área especial.** Inclui a área especial do Hyprland. |

### Janelas e apps

| Opção | Tipo | Padrão | Faixa | Descrição |
|---|---|---|---|---|
| `workspacePerWindow` | Bool | `0` | 0 / 1 | **Distribuir as janelas em áreas.** Janelas novas vão para a próxima área com espaço no mesmo monitor. Diálogos ficam com o app. |
| `workspaceWindowLimit` | Int | `1` | 1 a 100 | **Janelas por área.** Quantas janelas uma área recebe antes de passar para a próxima. Vale com a opção acima ligada. |
| `workspaceAppRules` | String | `""` | Regras | **Regras por app.** Escolha onde cada app abre. As regras valem mesmo sem distribuir as janelas. |

```lua
hl.config({ plugin = { overview = {
	workspacePerWindow = 1,
	workspaceWindowLimit = 2,
	workspaceAppRules = "org.gnome.Calculator=here;discord=group:Conversa;Spotify=group:Conversa",
} } })
```

As regras são separadas por `;`. Cada uma tem a classe da janela, `=` e um destes destinos:

- `own`: cada janela abre em uma área livre.
- `here`: abre na área em que você está, sem se separar.
- `group:Nome`: abre na área em que já está um app do mesmo grupo, em qualquer monitor. O primeiro abre em uma área livre.

`hyprctl clients` mostra a classe de cada janela aberta; maiúsculas e minúsculas são iguais. Dentro de um nome, escreva `;`, `=` e `%` como `%3B`, `%3D` e `%25`. Uma regra que não for entendida é ignorada. [O que estas opções não alteram](features.md#janelas-em-áreas-próprias).

### Animações

| Opção | Tipo | Padrão | Faixa | Descrição |
|---|---|---|---|---|
| `overrideAnimSpeed` | Float | `0.0` | 0 a 100 | **Duração geral.** Usada pela abertura e pelo fechamento deixados no automático. No automático, segue o Hyprland. Décimos de segundo. `0`: automático. |
| `animationFade` | Bool | `1` | 0 / 1 | **Esmaecer.** Permite que o painel esmaeça ao abrir e fechar. |
| `animationFadeOpen` | Bool | `1` | 0 / 1 | **Esmaecer ao abrir.** Precisa de "Esmaecer" ativado. |
| `animationFadeClose` | Bool | `1` | 0 / 1 | **Esmaecer ao fechar.** Precisa de "Esmaecer" ativado. |
| `animationOpenSpeed` | Float | `0.0` | 0 a 100 | **Duração da abertura.** No automático, usa a duração geral. Décimos de segundo. `0`: automático. |
| `animationCloseSpeed` | Float | `0.0` | 0 a 100 | **Duração do fechamento.** No automático, usa a duração geral. Décimos de segundo. `0`: automático. |
| `animationScrollSpeed` | Float | `0.0` | 0 a 100 | **Duração da rolagem.** No automático, usa a duração geral. Décimos de segundo. `0`: automático. Só é aplicada ao recarregar a configuração. |
| `workspaceExitAnimation` | Bool | `1` | 0 / 1 | **Esmaecer áreas removidas.** Uma área que some desaparece aos poucos. |
| `workspaceExitDuration` | Float | `200.0` | 0 a 2000 | **Duração da remoção.** Tempo para a área removida desaparecer. Milissegundos. |
| `workspaceEnterAnimation` | Bool | `1` | 0 / 1 | **Surgir áreas novas aos poucos.** Uma área nova aparece gradualmente. |
| `workspaceEnterDuration` | Float | `200.0` | 0 a 2000 | **Duração do surgimento.** Tempo para a área nova aparecer. Milissegundos. |
| `workspaceLayoutAnimation` | Bool | `1` | 0 / 1 | **Animar a reorganização.** As miniaturas deslizam até a nova posição. |
| `workspaceLayoutDuration` | Float | `200.0` | 0 a 2000 | **Duração da reorganização.** Tempo até as miniaturas chegarem à nova posição. Milissegundos. |
| `workspaceHoverAnimation` | Bool | `1` | 0 / 1 | **Animar o destaque do ponteiro.** O destaque sob o ponteiro muda gradualmente. |
| `workspaceHoverDuration` | Float | `150.0` | 0 a 2000 | **Duração do destaque.** Tempo que o destaque leva para mudar. Milissegundos. |
| `animationDragSpeed` | Float | `0.0` | 0 a 100 | **Duração do arraste.** Tempo dos efeitos ao arrastar uma janela. No automático, segue o Hyprland. Décimos de segundo. `0`: automático. Só é aplicada ao recarregar a configuração. |
| `dragScaleAnimation` | Bool | `1` | 0 / 1 | **Animar o tamanho no arraste.** A janela arrastada encolhe aos poucos sobre as miniaturas. |
| `dragOpacityAnimation` | Bool | `1` | 0 / 1 | **Animar a opacidade no arraste.** A cópia arrastada muda de opacidade aos poucos. |
| `animationBezier` | String | `""` |  | **Curva geral.** Nome de uma curva do Hyprland. Vazio segue o Hyprland. |
| `animationOpenBezier` | String | `""` |  | **Curva da abertura.** Vazio usa a curva geral. |
| `animationCloseBezier` | String | `""` |  | **Curva do fechamento.** Vazio usa a curva geral. |
| `animationScrollBezier` | String | `""` |  | **Curva da rolagem.** Vazio usa a curva geral. Só é aplicada ao recarregar a configuração. |
| `animationDragBezier` | String | `""` |  | **Curva do arraste.** Vazio segue o Hyprland. Só é aplicada ao recarregar a configuração. |

### Interações

| Opção | Tipo | Padrão | Faixa | Descrição |
|---|---|---|---|---|
| `exitOnClick` | Bool | `1` | 0 / 1 | **Fechar ao clicar fora.** Um clique fora das miniaturas fecha a visão geral. |
| `exitOnSwitch` | Bool | `0` | 0 / 1 | **Fechar ao trocar de área.** Escolher uma área fecha a visão geral. |
| `exitKey` | String | `"Escape"` |  | **Tecla para fechar.** Tecla que fecha a visão geral. Vazio desativa. |
| `autoDrag` | Bool | `1` | 0 / 1 | **Arrastar janelas das miniaturas.** Pressione uma janela na miniatura para levá-la a outra área. |
| `openOnDrag` | Bool | `0` | 0 / 1 | **Abrir ao arrastar uma janela.** A visão geral aparece quando você começa a mover uma janela. |
| `switchOnDrop` | Bool | `0` | 0 / 1 | **Acompanhar a janela solta.** Muda para a área que recebeu a janela. |
| `dragAlpha` | Float | `0.2` | 0 a 1 | **Opacidade da janela real.** Opacidade da janela em tamanho real enquanto você a arrasta sobre a visão geral. |
| `dragPreviewScale` | Float | `1.0` | 0.25 a 2 | **Tamanho da janela arrastada.** Tamanho da cópia que acompanha o ponteiro. |
| `dragPreviewOpacity` | Float | `0.95` | 0 a 1 | **Opacidade da janela arrastada.** Opacidade da cópia que acompanha o ponteiro. |
| `dragDestinationOpacity` | Float | `0.5` | 0 a 1 | **Opacidade da prévia do destino.** Mostra como a janela ficará na área de destino. |
| `dragGhostOpacity` | Float | `0.5` | 0 a 1 | **Opacidade da prévia simples.** Usada quando não é possível prever a posição exata. |
| `workspaceDragEnabled` | Bool | `1` | 0 / 1 | **Reordenar áreas.** Arraste uma área inteira para outra posição ou monitor. |
| `workspaceDragThreshold` | Float | `6.0` | 1 a 64 | **Distância para começar a arrastar.** Quanto o ponteiro anda até o clique virar arraste. Pixels. |
| `workspaceDragIndicator` | Bool | `1` | 0 / 1 | **Linha do destino.** Mostra onde a área será solta. |
| `workspaceDragIndicatorWidth` | Float | `4.0` | 1 a 32 | **Largura da linha do destino.** Espessura da linha que mostra o destino. Pixels. |
| `workspaceDragScale` | Float | `1.0` | 0.25 a 2 | **Tamanho da área arrastada.** Tamanho da cópia que acompanha o ponteiro. |
| `workspaceDragOpacity` | Float | `0.95` | 0 a 1 | **Opacidade da área arrastada.** Opacidade da cópia que acompanha o ponteiro. |
| `workspaceDragSourceOpacity` | Float | `0.25` | 0 a 1 | **Opacidade da origem.** Opacidade da área que fica no lugar enquanto você a arrasta. |
| `autoScroll` | Bool | `1` | 0 / 1 | **Rolar pelas bordas.** A faixa anda quando o ponteiro fica perto de uma ponta. |
| `autoScrollSpeed` | Float | `600.0` | 0 a 4000 | **Velocidade da rolagem pelas bordas.** Velocidade máxima da faixa. |
| `autoScrollEdgeSize` | Int | `100` | 0 a 10000 | **Zona da borda.** Largura da região que rola durante um arraste. Sem arrastar, usa no máximo 24 px. Pixels. |
| `autoScrollAcceleration` | Bool | `1` | 0 / 1 | **Aceleração gradual.** Rola mais rápido quanto mais perto da ponta estiver o ponteiro. |
| `scrollSensitivity` | Float | `2.0` | 0 a 20 | **Sensibilidade da roda.** Quanto a faixa anda a cada passo da roda do mouse. |
| `scrollReverse` | Bool | `0` | 0 / 1 | **Inverter a rolagem.** Troca o sentido da rolagem horizontal. |
| `swipeSensitivity` | Float | `2.0` | 0 a 20 | **Sensibilidade do deslize.** Quanto a faixa anda com um deslize horizontal. |
| `disableGestures` | Bool | `1` | 0 / 1 | **Desativar gestos.** Ignora os gestos do touchpad. |
| `reverseSwipe` | Bool | `0` | 0 / 1 | **Inverter o gesto de abertura.** Troca o sentido que abre a visão geral. |

### Monitores

| Opção | Tipo | Padrão | Faixa | Descrição |
|---|---|---|---|---|
| `reservedArea` | Int | `0` | 0 a 1000 | **Afastamento da borda.** Espaço extra entre a borda da tela e as miniaturas. Pixels. Somente leitura no Studio. |
| `drawActiveWorkspace` | Bool | `1` | 0 / 1 | **Mostrar a área atual.** Desativado, o lugar da área atual fica vazio. |
| `affectStrut` | Bool | `1` | 0 / 1 | **Abrir espaço para o painel.** As janelas encolhem para a faixa não cobri-las. Somente leitura no Studio. |
| `scaleDesktop` | Bool | `0` | 0 / 1 | **Reduzir a área de trabalho.** Encolhe toda a área de trabalho. Só funciona com "Abrir espaço para o painel" desativado. |
| `hideBackgroundLayers` | Bool | `0` | 0 / 1 | **Ocultar o papel de parede.** As miniaturas mostram só as janelas, sem o papel de parede. |
| `hideTopLayers` | Bool | `0` | 0 / 1 | **Ocultar barras.** Deixa painéis e barras fora das miniaturas. |
| `hideOverlayLayers` | Bool | `0` | 0 / 1 | **Ocultar notificações e sobreposições.** Deixa fora das miniaturas o que flutua por cima de tudo. |
| `hideRealLayers` | Bool | `1` | 0 / 1 | **Ocultar barras com a visão aberta.** Barras e notificações saem da tela enquanto a visão geral está aberta. |

### Desempenho

| Opção | Tipo | Padrão | Faixa | Descrição |
|---|---|---|---|---|
| `disableBlur` | Bool | `0` | 0 / 1 | **Desativar o desfoque.** Exige menos da placa de vídeo. |

## Dependências

- `scaleDesktop` exige `affectStrut` desativado.
- `overrideGaps` exige `affectStrut`.
