# Recursos

[English](../en/features.md) · [Português (Brasil)](../pt-BR/features.md) · [README](../../README.pt-BR.md)

Clique para selecionar uma área de trabalho; arraste janelas com o botão esquerdo e áreas de trabalho com o direito. Escape fecha a visão geral por padrão. Quando houver miniaturas fora da tela, mantenha o ponteiro dentro do painel junto à borda esquerda ou direita por 200 ms para revelar as áreas ocultas. Afaste o ponteiro para parar. `openOnDrag` abre a visão geral durante o arraste nativo. Os comandos abaixo atuam no monitor sob o cursor, ou em todos com `all`.

```lua
hl.plugin.overview.toggle()
hl.plugin.overview.open("all")
hl.plugin.overview.close("all")
```

```bash
hyprctl eval 'hl.plugin.overview.toggle("all")'
hyprctl -j hyprspace stats
```

## Rolagem pelas bordas

Com `autoScroll` ativo, a faixa se desloca apenas enquanto houver conteúdo oculto na direção escolhida. A zona de ativação sem arraste usa até 24 pixels lógicos de cada lado. Durante um arraste, a zona usa toda a largura configurada em `autoScrollEdgeSize`, sem espera adicional. O limite em ambos os casos é metade da largura do monitor.

Com `autoScrollAcceleration` ativo, a velocidade varia entre 20% e 100% de `autoScrollSpeed` conforme a proximidade da borda. Sem aceleração, a velocidade é constante. Definir a largura ou a velocidade como zero desativa os dois comportamentos.

## Horizon Studio

O [Horizon Studio](studio.md) é um aplicativo opcional para ajustar aparência e comportamento com prévia.
