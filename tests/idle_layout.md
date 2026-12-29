# Idle layout regression / Regressão de layout em repouso

## English

Use a disposable compositor, a static wallpaper and a still window. Open the overview with three workspaces and layout animations enabled. Keep the pointer outside the strip. With a 200 ms animation, allow at least 800 ms after each action. Capture the same output at its native resolution without the cursor, notifications or clocks.

For each prefix, save five PNG files. For example, use workspaceGap0 for an inherited gap changed to 60 logical pixels.

1. Save the original as `workspaceGap0-base.png`.
2. Apply the new value, leave the pointer still and save `workspaceGap0-idle.png`. Avoid intervening screenshots as they can trigger a frame.
3. Move into the strip and back, then save `workspaceGap0.png`.
4. Undo without moving and save `workspaceGap0-undo.png`.
5. Repeat the pointer movement and save `workspaceGap0-after.png`.

Run `python3 tests/idle_layout.py DIRECTORY workspaceGap0` with Pillow. Additional prefixes can follow. The offline check requires a visible change, identical applied frames and both restored frames equal to the original. Verify option readback separately.

## Português (Brasil)

Use um compositor descartável, papel de parede estático e uma janela sem movimento. Abra o overview com três áreas e animações de layout ativadas. Deixe o ponteiro fora da faixa. Para animações de 200 ms, aguarde pelo menos 800 ms após cada ação. Capture a mesma saída na resolução nativa, sem cursor, notificações ou relógios.

Salve cinco PNGs por prefixo. Por exemplo, use workspaceGap0 para o espaço herdado alterado para 60 pixels lógicos.

1. Salve a referência em `workspaceGap0-base.png`.
2. Aplique o valor sem mover o ponteiro e salve `workspaceGap0-idle.png`. Evite capturas intermediárias, que podem disparar um quadro.
3. Mova o ponteiro até a faixa e de volta, depois salve `workspaceGap0.png`.
4. Desfaça sem mover e salve `workspaceGap0-undo.png`.
5. Repita o movimento e salve `workspaceGap0-after.png`.

Execute `python3 tests/idle_layout.py DIRETÓRIO workspaceGap0` com Pillow. Aceita outros prefixos na sequência. A comparação local exige alteração visível, imagens idênticas após a aplicação e ambas as imagens restauradas iguais à original. Confira os valores das opções separadamente.
