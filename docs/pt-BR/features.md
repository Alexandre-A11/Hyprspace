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

## Janelas em áreas próprias

Com `workspacePerWindow`, cada janela nova abre na próxima área de trabalho livre do mesmo monitor, e a tela acompanha. Se a área atual estiver vazia, a janela fica nela. Com `workspaceWindowLimit`, cada área recebe mais janelas antes de passar para a próxima. Regras por app criam exceções: um app pode abrir sempre separado, sempre onde você está ou dividir uma área com um grupo de apps, seja qual for o número dela. Tudo vem desligado. [Opções e exemplos](configuration.md#janelas-e-apps).

O limite conta janelas, não apps, e deixa os diálogos de fora. Apps que abrem separados, grupos e janelas em tela cheia não dividem a área com outros por causa dele, e um grupo pode passar do limite.

Estas janelas ficam onde o Hyprland as coloca:

- Diálogos e outras janelas que pertencem a um app.
- Com a opção geral, janelas pequenas de tamanho fixo. Para separá-las, crie uma regra para o app.
- Janelas com área definida pelas suas próprias regras, em uma área especial, fixadas ou abertas como aba de um grupo de janelas.
- Janelas já abertas. Você continua podendo mover qualquer janela à mão.

Uma janela que abre fora da vista, ou que pede para não receber o foco, é posicionada sem mudar o que você está vendo.

## Horizon Studio

O [Horizon Studio](studio.md) é um aplicativo opcional para ajustar aparência e comportamento com prévia.
