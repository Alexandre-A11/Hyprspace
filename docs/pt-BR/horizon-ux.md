# Horizon Studio · decisão visual da V11.3

[English](../en/horizon-ux.md) · [Planejamento](roadmap.md)

**Direção oficial aprovada em 13/12/2026 · A — Horizon Preferences.** A aprovação define identidade, estrutura e navegação. A implementação foi aprovada em 28/12/2026, com os limites listados no [guia do Studio](studio.md#limites). Mudanças significativas exigem justificativa e nova avaliação visual.

## Referência de implementação

[Preferences.qml](../../prototypes/studio/Preferences.qml) no commit `62d0009` é a referência. Execute `qml6 prototypes/studio/Preferences.qml` na raiz com Qt Quick Controls. Use Ctrl+K para “transparência” ou “opacity”, Escape para sair e Avançado → Chaves para detalhes técnicos. Em **Testar exemplo**, revise, simule e desfaça.

Preservar a barra lateral por categorias, busca global no topo, faixa interativa compacta acima dos ajustes, linhas com descrições e controles alinhados, rodapé de ações e revisão em largura total. Manter temas claro e escuro e cores opcionais do Noctalia. Evitar cartões repetitivos e mostrar detalhes avançados sob demanda. A proposta B fica arquivada em `Workspace.qml`, sem evolução, modo alternativo ou navegação híbrida.

Na V11.3 C, as páginas QML cuidam da composição e navegação. Componentes reutilizáveis recebem valores e emitem intenções. O modelo expõe o catálogo e os estados do backend, responsável pela validação, rascunho, IPC e recuperação. Não transportar as listas e regras fictícias do protótipo para produção. Na V11.3 D, a prévia permanece na faixa da proposta A.

Oito exemplos locais demonstram controles e rascunhos. Limites, modo de rótulo simplificado, margem, dimensões, cores e janelas são ilustrativos. Nenhuma leitura do desktop, IPC, gravação, tema externo ou recuperação real. O comando de desfazer volta ao início da simulação. Os exemplos são independentes dos lotes de homologação.

## Referências e decisões

| Consulta | Decisão e motivo |
|---|---|
| Refero · [Linear](https://refero.design/pages/068eb844-e9aa-4d77-8caa-fd08bec6d252) e [Missive](https://refero.design/pages/b68eb3ef-8d35-4403-b6cc-aea2f84f1e0d) | A agrupa linhas com ajuda adjacente e busca global para encontrar opções sem saber o nome da seção. |
| Refero · [Rise](https://refero.design/pages/23dad935-e5a0-4b4f-8da6-02f9f3894327) | Destacar a categoria ativa e alinhar cada controle com a ajuda correspondente para facilitar a leitura sem cartões. |
| Refero · [Raycast](https://refero.design/pages/16615fbc-f618-472a-a517-0453cf9c449a) | Exibir atalhos junto às ações para ensinar o teclado durante o uso. |
| Refero · [Vimeo](https://refero.design/pages/ea70ca5b-e8a8-4167-b812-15ec0a3bc824) e [Linktree](https://refero.design/flows/12397) | No estudo arquivado, B mantém o resultado ao lado da edição para comparar sem trocar de tela. |
| Refero · [Linear](https://refero.design/flows/6689), [Typeform](https://refero.design/flows/5588) e [Zendesk](https://refero.design/pages/a2a05629-e777-408f-a92f-37c11b3b7f34) | Prévia imediata, revisão explícita e confirmação antes de perder trabalho ao sair. A confirmação de saída permanece um requisito de produção. |
| Estilos Refero de Linear, Raycast e Notion | Hierarquia por luminosidade nas superfícies escuras, ação compacta e fundo neutro no modo claro. Manter marca Horizon e limitar o destaque à seleção, ao foco e à ação principal. |
| Documentação complementar de [Apple](https://support.apple.com/guide/imac/system-settings-apda966cb8af/2025/mac/26), [GNOME](https://help.gnome.org/gnome-help/look-background.html.pt) e [KDE](https://docs.kde.org/trunk_kf6/en/systemsettings/systemsettings/modules.html) | Busca transversal, escolha de tema e distinção entre padrão, descartar e aplicar reduzem erros de escopo. |

## Contrato de implementação

- Usar o esquema tipado como fonte única. Nome, descrição, dependências, unidade, valor especial, padrão, atual e rascunho para cada chave nos dois idiomas. Avançado revela a chave. Buscar também por sinônimo, sem depender de acentos. Associar seletor a enumeração, interruptor a booleano, campo exato e controle deslizante a intervalo e amostra a cor. Preservar expressões Lua.
- Reutilizar HorizonTheme.qml, controles de StudioConcept.qml e HorizonPreview.qml como estudo. Noto Sans de referência, validar Inter com fallback. Título 24, corpo 14, ajuda 13, legenda 12 em pixels lógicos. Unidade 4, intervalos 8/12/16, raio 8. Fundo e painel neutros, divisores finos, lavanda no escuro e violeta no claro. Ícones simples com nome acessível. Diferenciar seleção, ponteiro, pressionado, foco e indisponibilidade. Aceitar papéis semânticos do Noctalia opcionalmente, validar contraste e recorrer à paleta local se necessário.
- A faixa de prévia deriva somente do rascunho e de geometria conhecida. Calcular escala e limites por monitor. Renderizar sob demanda, suspender oculto, manter janelas sintéticas. Seleção por teclado ou ponteiro leva ao mesmo ajuste. Comparar altura, margem, posição e opacidade com o plugin em dois monitores. Documentar desvios e marcar efeitos sem simulação. Nunca acionar IPC ao navegar.
- Padrão individual ou global cria rascunho revisável. Descartar volta ao atual. Mostrar antes e depois, destino e contagem. Aplicar na sessão e salvar em arquivo exigem ações distintas. Bloquear duplicação durante operação. Em conflito ou leitura incerta, identificar chaves, interromper escrita e reler antes de oferecer recuperação. Sinalizar erro por texto e ícone. Verificar desfazer contra a referência original e proteger o fechamento pendente.

## Critérios permanentes de aprovação

1. Uma pessoa sem conhecimento de Lua encontra opacidade por categoria e sinônimo, altera, revisa, descarta, restaura e desfaz sem ajuda. Registrar erros e dúvidas. Exigir conclusão de todas as tarefas e reconhecimento correto do destino antes de confirmar.
2. Verificar quatro telas, ambos os idiomas e temas em 850×600, 944×1034, 1280×720 e 1920×1080 a 100%, 125% e 150%. Zero corte, sobreposição ou controle inacessível. Tab e Shift+Tab em ordem, foco visível, Enter/Espaço, Escape, Ctrl+K e leitor de tela. Contraste mínimo de 4,5 para 1 em texto comum e 3 para 1 em elementos essenciais.
3. Executar `qmltestrunner -input prototypes/studio/tests` com QT_QPA_PLATFORM=offscreen e cada QT_SCALE_FACTOR. O teste cobre o tema inicial de cada proposta, limites de texto, busca e estado local. Inspeção visual, temas invertidos, teclado completo e Wayland continuam obrigatórios.
4. Comparar com a mesma build sem prévia em três execuções de 60 s. Exigir zero IPC de escrita na prévia, zero repinturas periódicas ociosas, sem crescimento contínuo de memória e sem regressão de CPU ou tempo de quadro p95 além da variação da referência. Repetir testes do backend, verificar reversão e hashes e obter aceite funcional e visual separados.
