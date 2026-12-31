<div align="center">

[English](README.md) · **Português (Brasil)**

<img src="assets/brand/banner-pt-BR.svg" alt="Hyprspace" width="100%">

[![License: GPL v2](https://img.shields.io/badge/license-GPL--2.0-blue)](LICENSE)

</div>

## Sobre

Fork independente do [Hyprspace original](https://github.com/KZDKM/Hyprspace), com foco em gerenciamento dinâmico de workspaces, inspirado no Niri.

## Recursos

- Workspaces dinâmicas independentes por monitor, com compactação automática.
- Miniaturas de janelas em tempo real.
- Arraste de janelas e reordenação e transferência de workspaces entre monitores.
- Aparência personalizável, cantos arredondados e animações.
- Redesenho orientado a eventos.
- [Distribuição opcional de janelas novas](docs/pt-BR/features.md#janelas-em-áreas-próprias) entre workspaces, com limite e regras por app.
- Aplicativo opcional de configuração com prévia, salvamento e perfis.

## Compatibilidade e instalação

Validado localmente apenas no Hyprland 0.57.2. Outras versões e métodos de instalação ainda precisam de validação. Plugins devem ser compilados com headers compatíveis com a versão instalada do compositor.

A compilação manual utiliza `make all` na raiz do repositório, com as dependências de desenvolvimento do Hyprland instaladas. Não carregue a biblioteca junto com outra versão do Hyprspace. Consulte os guias abaixo.

## Horizon Studio

<img src="assets/studio/overview-pt-BR.png" alt="Janela de configuração do Horizon Studio" width="100%">

Um aplicativo opcional em Qt 6, em português brasileiro e inglês. Não muda nada até você aplicar, nunca edita a sua configuração e guarda backups do que salva. [Guia do Studio](docs/pt-BR/studio.md).

## Créditos e licença

Baseado no Hyprspace de [KZDKM](https://github.com/KZDKM) e seus colaboradores. Este fork contém modificações independentes; não é uma versão oficial do upstream. Distribuído sob a [licença original GPL-2.0](LICENSE).

## Documentação

[instalação](docs/pt-BR/installation.md) · [Studio](docs/pt-BR/studio.md) · [configuração](docs/pt-BR/configuration.md) · [recursos](docs/pt-BR/features.md) · [solução de problemas](docs/pt-BR/troubleshooting.md) · [histórico](docs/pt-BR/changelog.md) · [planejamento](docs/pt-BR/roadmap.md)
