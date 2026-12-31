# Horizon Studio

[English](../en/studio.md) · [Português (Brasil)](../pt-BR/studio.md) · [README](../../README.pt-BR.md)

<img src="../../assets/studio/overview-pt-BR.png" alt="Horizon Studio com a prévia simulada e os ajustes mais usados" width="100%">

Um aplicativo opcional em Qt 6 que ajusta o Hyprspace enquanto você vê uma prévia simulada. É compilado à parte, e o plugin não depende dele. [Como compilar](installation.md#horizon-studio).

## Alterar ajustes

1. Mude um valor. Ele vira um **rascunho**, e nada chega ao Hyprland ainda.
2. **Revisar** lista cada alteração, antes e depois. Retire o que não quiser.
3. **Aplicar nesta sessão** grava os valores e os relê. **Desfazer** volta aos originais.
4. **Salvar** os mantém depois de reiniciar. Depende da linha abaixo.

Busque com Ctrl+K, em português ou inglês. Tudo funciona pelo teclado.

## Manter as alterações depois de reiniciar

O Studio nunca edita a sua configuração. Adicione esta linha ao final do `hyprland.lua`, depois da configuração do Hyprspace, e recarregue o Hyprland:

```lua
pcall(require, "horizon-studio")
```

Os valores salvos ficam em um arquivo próprio, `horizon-studio.lua`, e têm prioridade sobre a sua configuração. Em **Perfis e backups** você pode remover um deles, para devolver o controle à sua configuração, ou restaurar um backup anterior. [Como o salvamento funciona](../../settings/docs/V11.2B-persistence.md#português-do-brasil).

## Janelas e apps

<img src="../../assets/studio/windows-pt-BR.png" alt="Página Janelas e apps com limite de duas janelas, um grupo e uma exceção" width="100%">

Esta página define [onde as janelas abrem](features.md#janelas-em-áreas-próprias) e quantas cabem em cada área. Para criar uma regra, escolha um app entre os que estão abertos, ou digite a classe da janela, e marque área própria, onde você está ou um grupo. Renomear um grupo vale para todos os apps dele. As regras passam pelo mesmo rascunho, revisão e salvamento dos outros ajustes.

## Perfis

Um perfil guarda, com um nome, os valores ativos de todos os ajustes editáveis, exceto as regras por app. Usar um deles prepara um rascunho para revisão. Perfis podem ser exportados e importados; um arquivo com qualquer problema é recusado e não altera nada. [Detalhes dos perfis e formato do arquivo](../../settings/docs/V11.4-profiles.md#v114--perfis).

## Limites

- O Studio edita 79 das 109 opções. Cores, outros textos, reservas de layout e opções que exigem recarga aparecem somente para leitura, para não substituir as cores do tema nem as expressões Lua.
- A prévia é simulada. Não mostra desfoque, animações, arraste nem sobreposições de cor.
- Alterações da sessão valem até o Hyprland recarregar a configuração.
- Testado somente no Hyprland 0.57.2, com configuração em Lua, e Qt 6.12.1.
- Não foi testado com leitor de tela. Arrastar um controle deslizante com a prévia visível usou cerca do dobro de CPU da mesma tela sem ela.
