# Solução de problemas

[English](../en/troubleshooting.md) · [Português (Brasil)](../pt-BR/troubleshooting.md) · [README](../../README.pt-BR.md)

## Plugin

Confira a versão do compositor e a lista de plugins. Erros de ABI exigem recompilação com headers correspondentes. Se as opções Lua ficarem desconhecidas após a troca de biblioteca, restaure a configuração anterior e reinicie a sessão. Remova dados pessoais antes de publicar logs. Estatísticas de renderização não equivalem a FPS.

```bash
hyprctl version
hyprctl plugin list
hyprctl configerrors
hyprctl -j hyprspace stats
```

`hyprctl dispatch overview:toggle` falha com a configuração em Lua. Use `hyprctl eval 'hl.plugin.overview.toggle("all")'`.

## Horizon Studio

| O que aparece | O que fazer |
|---|---|
| Os valores não são lidos | Confira se o plugin está carregado na sessão em que o Studio roda. |
| **Salvar** não é oferecido | Adicione a linha de carregamento descrita no [guia do Studio](studio.md#manter-as-alterações-depois-de-reiniciar), recarregue o Hyprland e atualize o Studio. |
| Salvo, mas o valor ativo é outro | Outro arquivo define a mesma opção depois. Carregue o arquivo do Studio por último. |
| O arquivo do Studio foi editado à mão | O Studio não o sobrescreve. Restaure um backup em **Perfis e backups**. |
| Algo ficou estranho depois de aplicar | Escolha **Desfazer** ou recarregue o Hyprland para descartar as alterações da sessão. |
