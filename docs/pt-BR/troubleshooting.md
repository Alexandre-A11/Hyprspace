# Solução de problemas

[English](../en/troubleshooting.md) · [Português (Brasil)](../pt-BR/troubleshooting.md) · [README](../../README.pt-BR.md)

Confira a versão do compositor e a lista de plugins. Erros de ABI exigem recompilação com headers correspondentes. Se opções Lua forem desconhecidas após troca de biblioteca, restaure a configuração anterior e reinicie a sessão. Não publique logs sem remover dados pessoais. Estatísticas de renderização não equivalem a FPS.

```bash
hyprctl version
hyprctl plugin list
hyprctl configerrors
hyprctl -j hyprspace stats
```
