#!/usr/bin/env python3
"""linux_settings_gen.py: the table of the Linux settings program (GT5/linux/settings_menu.py), made from the same
sources as the Windows launcher's pages, so that the two never drift apart.

    python GT5/scripts/linux_settings_gen.py [--runtime DIR]          write GT5/linux/settings_pages.json
    python GT5/scripts/linux_settings_gen.py --check [--runtime DIR]  change nothing; exit 1 when the file is not
                                                                      what today's sources make

Read: the launcher (share_docs/launcher/GT5Launcher.cs: its pages, headings, rows, choices, class T's English and
Chinese texts, the Detail ladder), the game's code through settings_inventory.py and renderer_parity.py (whether
each setting does anything in the Linux build), and GT5/play.sh (the values it starts with, its Steam Deck block).
The other languages are not copied: the program reads GT5/lang/<code>.txt, keyed by the English text, as the
launcher does. Only the program's own few words (UI below) are kept here, in every language.

The table holds no dates, paths or anything from this PC, so the same sources always make the same file
(linux_check.py's "settings" check and ship.ps1 compare it). Standard library only (plus the two scripts above).
"""
import argparse
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
GT5 = os.path.dirname(HERE)
DEV = os.path.dirname(GT5)
sys.path.insert(0, HERE)

OUT = os.path.join(GT5, "linux", "settings_pages.json")
LAUNCHER = os.path.join(DEV, "share_docs", "launcher", "GT5Launcher.cs")
PLAY_SH = os.path.join(GT5, "play.sh")

# The launcher's pages in its own order (LauncherForm: names[]); Play, Online parties and Help have no settings rows.
PAGES = [("Display", "nav.display"), ("Detail", "nav.detail"), ("Controls", "nav.controls"), ("Game", "nav.game"),
         ("Mods", "nav.mods"), ("Lan", "nav.lan"), ("Updates", "nav.updates")]

# Languages: (code, name in itself). en and zh are in the launcher's texts; the rest in GT5/lang/<code>.txt.
LANGS = [("en", "English"), ("zh", "中文（简体）"), ("es", "Español"), ("pt-br", "Português (Brasil)"),
         ("fr", "Français"), ("it", "Italiano"), ("de", "Deutsch")]

# What the Linux build does with a setting, where the code alone can't say it (each checked by hand, 17 Dec 2026):
# (verdict, reason). Verdicts: yes, no, detail (needs GT5_LINUX_DETAIL), native (needs GT5_PPU_NATIVE).
OVERRIDES = {
    # Anti-aliasing: SMAA is DirectX 12's (src/gt5_smaa.cpp is not in GT5/linux/CMakeLists.txt); DLSS and FSR come as
    # Windows plug-ins (rsx_vulkan_win32.c is empty off Windows). rsx_draw_engine.c reads LD_AA, but with no upscaler.
    "LD_AA": ("no", "windows"),
    # The Detail step: this program writes the step's settings itself, as the launcher does (DetailApply).
    "GT5_DETAIL": ("yes", ""),
    # The launcher's own language: on Linux, this program's.
    "GT5_LAUNCHER_LANG": ("yes", ""),
    "GT5_RENDERER": ("no", "vulkan"),
    # [curhide] #185: the pointer is hidden by the Windows window's WM_SETCURSOR (menu/gt5_menu.cpp); the SDL window has none.
    "GT5_CURSOR_HIDE": ("no", "windows"),
    # gt5_telemetry.cpp gathers these, the F1 overlay (menu/gt5_menu.cpp, gt5_hud_edit_ui.h) draws them, and Linux has
    # no overlay yet (as GT5_HUD_RADAR in renderer_parity.LINUX_FACTS)
    **{k: ("no", "overlay") for k in ("GT5_HUD_SECTORS", "GT5_HUD_FUEL", "GT5_HUD_RADAR_STYLE", "GT5_HUD_RADAR_RANGE",
                                      "GT5_HUD_RADAR_POS", "GT5_HUD_RADAR_X", "GT5_HUD_RADAR_Y", "GT5_HUD_RADAR_SIZE",
                                      "GT5_HUD_RADAR", "GT5_HUD_INPUTS", "GT5_HUD_DELTA")},
}

# The program's own words, in every language. {0} is filled in by the program.
UI = {
    "title": {"en": "GT5 Recomp settings", "zh": "GT5 Recomp 设置", "es": "Ajustes de GT5 Recomp",
              "pt-br": "Configurações do GT5 Recomp", "fr": "Réglages de GT5 Recomp", "it": "Impostazioni di GT5 Recomp",
              "de": "GT5 Recomp – Einstellungen"},
    "saved_note": {"en": "Each change is saved at once in GT5/settings.sh and counts from the next start of the game.",
                   "zh": "每次更改都会立即保存到 GT5/settings.sh，下次启动游戏时生效。",
                   "es": "Cada cambio se guarda al momento en GT5/settings.sh y cuenta desde el próximo inicio del juego.",
                   "pt-br": "Cada mudança é salva na hora em GT5/settings.sh e vale a partir do próximo início do jogo.",
                   "fr": "Chaque changement est enregistré tout de suite dans GT5/settings.sh et compte au prochain lancement du jeu.",
                   "it": "Ogni modifica viene salvata subito in GT5/settings.sh e vale dal prossimo avvio del gioco.",
                   "de": "Jede Änderung wird sofort in GT5/settings.sh gespeichert und gilt ab dem nächsten Spielstart."},
    "keys": {"en": "Arrows: move   Enter: change   Esc: back   Q: quit",
             "zh": "方向键：移动   Enter：更改   Esc：返回   Q：退出",
             "es": "Flechas: mover   Enter: cambiar   Esc: volver   Q: salir",
             "pt-br": "Setas: mover   Enter: mudar   Esc: voltar   Q: sair",
             "fr": "Flèches : déplacer   Entrée : changer   Échap : retour   Q : quitter",
             "it": "Frecce: muovi   Invio: cambia   Esc: indietro   Q: esci",
             "de": "Pfeile: bewegen   Enter: ändern   Esc: zurück   Q: beenden"},
    "pad_keys": {"en": "Controller: D-pad to move, A to change, B to go back, Start to quit",
                 "zh": "手柄：十字键移动，A 更改，B 返回，Start 退出",
                 "es": "Mando: cruceta para mover, A para cambiar, B para volver, Start para salir",
                 "pt-br": "Controle: direcional para mover, A para mudar, B para voltar, Start para sair",
                 "fr": "Manette : croix pour se déplacer, A pour changer, B pour revenir, Start pour quitter",
                 "it": "Controller: croce per muoverti, A per cambiare, B per tornare, Start per uscire",
                 "de": "Controller: Steuerkreuz zum Bewegen, A zum Ändern, B zurück, Start zum Beenden"},
    "not_linux": {"en": "Not on Linux", "zh": "Linux 上没有", "es": "No en Linux", "pt-br": "Não no Linux",
                  "fr": "Pas sous Linux", "it": "Non su Linux", "de": "Nicht unter Linux"},
    "why_windows": {"en": "Windows only, so far.", "zh": "目前仅限 Windows。", "es": "Por ahora solo en Windows.",
                    "pt-br": "Por enquanto só no Windows.", "fr": "Pour l'instant sous Windows seulement.",
                    "it": "Per ora solo su Windows.", "de": "Bisher nur unter Windows."},
    "why_dx12": {"en": "DirectX 12 only (Windows).", "zh": "仅限 DirectX 12（Windows）。", "es": "Solo DirectX 12 (Windows).",
                 "pt-br": "Só DirectX 12 (Windows).", "fr": "DirectX 12 seulement (Windows).",
                 "it": "Solo DirectX 12 (Windows).", "de": "Nur DirectX 12 (Windows)."},
    "why_launcher": {"en": "Part of the Windows launcher.", "zh": "属于 Windows 启动器。",
                     "es": "Parte del lanzador de Windows.", "pt-br": "Parte do inicializador do Windows.",
                     "fr": "Fait partie du lanceur Windows.", "it": "Parte del launcher di Windows.",
                     "de": "Teil des Windows-Launchers."},
    "why_overlay": {"en": "Drawn by the in-game F1 overlay, which Linux doesn't have yet.",
                    "zh": "由游戏内 F1 叠加层绘制，Linux 目前还没有。",
                    "es": "Lo dibuja la capa F1 del juego, que Linux aún no tiene.",
                    "pt-br": "Desenhado pela sobreposição F1 do jogo, que o Linux ainda não tem.",
                    "fr": "Dessiné par la surcouche F1 du jeu, que Linux n'a pas encore.",
                    "it": "Disegnato dall'overlay F1 del gioco, che Linux non ha ancora.",
                    "de": "Vom F1-Overlay im Spiel gezeichnet, das Linux noch nicht hat."},
    "why_vulkan": {"en": "Linux always uses Vulkan.", "zh": "Linux 始终使用 Vulkan。", "es": "Linux usa siempre Vulkan.",
                   "pt-br": "O Linux sempre usa Vulkan.", "fr": "Linux utilise toujours Vulkan.",
                   "it": "Linux usa sempre Vulkan.", "de": "Linux nutzt immer Vulkan."},
    "needs_full": {"en": "Needs the full Linux build: GT5_LINUX_FULL=1 bash setup.sh",
                   "zh": "需要完整的 Linux 版本：GT5_LINUX_FULL=1 bash setup.sh",
                   "es": "Necesita la compilación completa de Linux: GT5_LINUX_FULL=1 bash setup.sh",
                   "pt-br": "Precisa da compilação completa do Linux: GT5_LINUX_FULL=1 bash setup.sh",
                   "fr": "Demande la version Linux complète : GT5_LINUX_FULL=1 bash setup.sh",
                   "it": "Serve la build Linux completa: GT5_LINUX_FULL=1 bash setup.sh",
                   "de": "Braucht den vollen Linux-Build: GT5_LINUX_FULL=1 bash setup.sh"},
    "build_full": {"en": "This build has the Detail settings (GT5_LINUX_FULL).",
                   "zh": "此版本包含细节设置（GT5_LINUX_FULL）。",
                   "es": "Esta compilación tiene los ajustes de Detalle (GT5_LINUX_FULL).",
                   "pt-br": "Esta compilação tem as configurações de Detalhe (GT5_LINUX_FULL).",
                   "fr": "Cette version a les réglages de Détail (GT5_LINUX_FULL).",
                   "it": "Questa build ha le impostazioni di Dettaglio (GT5_LINUX_FULL).",
                   "de": "Dieser Build hat die Detail-Einstellungen (GT5_LINUX_FULL)."},
    "build_std": {"en": "Rows marked * need the full Linux build: GT5_LINUX_FULL=1 bash setup.sh",
                  "zh": "标有 * 的项需要完整的 Linux 版本：GT5_LINUX_FULL=1 bash setup.sh",
                  "es": "Las filas con * necesitan la compilación completa: GT5_LINUX_FULL=1 bash setup.sh",
                  "pt-br": "As linhas com * precisam da compilação completa: GT5_LINUX_FULL=1 bash setup.sh",
                  "fr": "Les lignes marquées * demandent la version complète : GT5_LINUX_FULL=1 bash setup.sh",
                  "it": "Le righe con * richiedono la build completa: GT5_LINUX_FULL=1 bash setup.sh",
                  "de": "Mit * markierte Zeilen brauchen den vollen Build: GT5_LINUX_FULL=1 bash setup.sh"},
    "playsh_value": {"en": "play.sh starts with: {0}", "zh": "play.sh 的初始值：{0}", "es": "play.sh empieza con: {0}",
                     "pt-br": "play.sh começa com: {0}", "fr": "play.sh démarre avec : {0}",
                     "it": "play.sh parte con: {0}", "de": "play.sh startet mit: {0}"},
    "deck_value": {"en": "Steam Deck settings: {0}", "zh": "Steam Deck 设置：{0}", "es": "Ajustes de Steam Deck: {0}",
                   "pt-br": "Configurações do Steam Deck: {0}", "fr": "Réglages Steam Deck : {0}",
                   "it": "Impostazioni Steam Deck: {0}", "de": "Steam-Deck-Einstellungen: {0}"},
    "not_set": {"en": "not set", "zh": "未设置", "es": "sin fijar", "pt-br": "não definido", "fr": "non défini",
                "it": "non impostato", "de": "nicht gesetzt"},
    "other": {"en": "Other value…", "zh": "其他值…", "es": "Otro valor…", "pt-br": "Outro valor…",
              "fr": "Autre valeur…", "it": "Altro valore…", "de": "Anderer Wert…"},
    "type_value": {"en": "Type the value, then Enter (empty: not set). Esc: keep it as it is.",
                   "zh": "输入值后按 Enter（留空：不设置）。Esc：保持不变。",
                   "es": "Escribe el valor y pulsa Enter (vacío: sin fijar). Esc: dejarlo como está.",
                   "pt-br": "Digite o valor e Enter (vazio: não definido). Esc: deixar como está.",
                   "fr": "Tapez la valeur puis Entrée (vide : non défini). Échap : laisser tel quel.",
                   "it": "Scrivi il valore e premi Invio (vuoto: non impostato). Esc: lascia com'è.",
                   "de": "Wert eingeben, dann Enter (leer: nicht gesetzt). Esc: so lassen."},
    "custom": {"en": "Custom", "zh": "自定义", "es": "Personalizado", "pt-br": "Personalizado", "fr": "Personnalisé",
               "it": "Personalizzato", "de": "Eigene"},
    "on": {"en": "On", "zh": "开", "es": "Sí", "pt-br": "Ligado", "fr": "Oui", "it": "Sì", "de": "An"},
    "off": {"en": "Off", "zh": "关", "es": "No", "pt-br": "Desligado", "fr": "Non", "it": "No", "de": "Aus"},
    "linux_page": {"en": "Linux and Steam Deck", "zh": "Linux 与 Steam Deck", "es": "Linux y Steam Deck",
                   "pt-br": "Linux e Steam Deck", "fr": "Linux et Steam Deck", "it": "Linux e Steam Deck",
                   "de": "Linux und Steam Deck"},
    "language": {"en": "Language", "zh": "语言", "es": "Idioma", "pt-br": "Idioma", "fr": "Langue", "it": "Lingua",
                 "de": "Sprache"},
    "lang_system": {"en": "As the system", "zh": "跟随系统", "es": "Como el sistema", "pt-br": "Como o sistema",
                    "fr": "Comme le système", "it": "Come il sistema", "de": "Wie das System"},
    "no_address": {"en": "No network address found", "zh": "未找到网络地址", "es": "No se encontró ninguna dirección de red",
                   "pt-br": "Nenhum endereço de rede encontrado", "fr": "Aucune adresse réseau trouvée",
                   "it": "Nessun indirizzo di rete trovato", "de": "Keine Netzwerkadresse gefunden"},
    "deck_label": {"en": "Steam Deck settings", "zh": "Steam Deck 设置", "es": "Ajustes de Steam Deck",
                   "pt-br": "Configurações do Steam Deck", "fr": "Réglages Steam Deck",
                   "it": "Impostazioni Steam Deck", "de": "Steam-Deck-Einstellungen"},
    "deck_help": {"en": "Settings for the Deck's processor, from what Deck players measured (races at 15-20 frames a "
                        "second, the processor being the limit): a 1280x800 window, the game at 30 frames a second at "
                        "its real speed (a third less work), and the Detail step Very light. A setting you set yourself "
                        "still wins. In the Deck's Performance menu leave the refresh rate at 60 Hz.",
                  "zh": "适合 Deck 处理器的设置，依据 Deck 玩家的实测（比赛约 15-20 帧，瓶颈在处理器）：1280x800 窗口，"
                        "游戏以真实速度每秒 30 帧（工作量少三分之一），细节档位“非常轻”。你自己设置的项仍然优先。"
                        "在 Deck 的性能菜单中，刷新率保持 60 Hz。",
                  "es": "Ajustes para el procesador de la Deck, según lo que midieron sus jugadores (carreras a 15-20 "
                        "imágenes por segundo, limitadas por el procesador): ventana de 1280x800, el juego a 30 imágenes "
                        "por segundo a su velocidad real (un tercio menos de trabajo) y el paso de Detalle Muy ligero. "
                        "Un ajuste que pongas tú sigue mandando. En el menú Rendimiento de la Deck deja la frecuencia "
                        "en 60 Hz.",
                  "pt-br": "Configurações para o processador do Deck, a partir do que os jogadores mediram (corridas a "
                           "15-20 quadros por segundo, limitadas pelo processador): janela de 1280x800, o jogo a 30 "
                           "quadros por segundo na velocidade real (um terço menos de trabalho) e o passo de Detalhe "
                           "Muito leve. Uma configuração sua continua valendo. No menu Desempenho do Deck deixe a taxa "
                           "de atualização em 60 Hz.",
                  "fr": "Réglages pour le processeur du Deck, d'après les mesures des joueurs (courses à 15-20 images "
                        "par seconde, limitées par le processeur) : fenêtre 1280x800, le jeu à 30 images par seconde à "
                        "sa vraie vitesse (un tiers de travail en moins) et le palier de Détail Très léger. Un réglage "
                        "que vous fixez vous-même reste prioritaire. Dans le menu Performances du Deck, laissez la "
                        "fréquence à 60 Hz.",
                  "it": "Impostazioni per il processore del Deck, da quanto misurato dai giocatori (gare a 15-20 "
                        "fotogrammi al secondo, limitate dal processore): finestra 1280x800, il gioco a 30 fotogrammi al "
                        "secondo alla sua velocità reale (un terzo di lavoro in meno) e il livello di Dettaglio Molto "
                        "leggero. Un'impostazione messa da te vale comunque. Nel menu Prestazioni del Deck lascia la "
                        "frequenza a 60 Hz.",
                  "de": "Einstellungen für den Prozessor des Decks, nach dem, was Deck-Spieler gemessen haben (Rennen "
                        "mit 15-20 Bildern pro Sekunde, der Prozessor ist die Grenze): ein 1280x800-Fenster, das Spiel "
                        "mit 30 Bildern pro Sekunde in echter Geschwindigkeit (ein Drittel weniger Arbeit) und die "
                        "Detailstufe Sehr leicht. Was du selbst einstellst, gilt weiter. Im Leistungsmenü des Decks die "
                        "Bildwiederholrate auf 60 Hz lassen."},
    "deck_suggest": {"en": "This is a Steam Deck: the Steam Deck settings (Linux and Steam Deck page) are made for it.",
                     "zh": "这是一台 Steam Deck：“Linux 与 Steam Deck”页面中的 Steam Deck 设置就是为它准备的。",
                     "es": "Esto es una Steam Deck: los Ajustes de Steam Deck (página Linux y Steam Deck) están hechos para ella.",
                     "pt-br": "Este é um Steam Deck: as Configurações do Steam Deck (página Linux e Steam Deck) foram feitas para ele.",
                     "fr": "Ceci est un Steam Deck : les Réglages Steam Deck (page Linux et Steam Deck) sont faits pour lui.",
                     "it": "Questo è uno Steam Deck: le Impostazioni Steam Deck (pagina Linux e Steam Deck) sono fatte per lui.",
                     "de": "Das ist ein Steam Deck: die Steam-Deck-Einstellungen (Seite Linux und Steam Deck) sind dafür gemacht."},
    "fullscreen": {"en": "Full screen", "zh": "全屏", "es": "Pantalla completa", "pt-br": "Tela cheia",
                   "fr": "Plein écran", "it": "Schermo intero", "de": "Vollbild"},
    "fullscreen_help": {"en": "Borderless full screen. On a Steam Deck in Game Mode leave it off: Steam already shows "
                              "the window full screen.",
                        "zh": "无边框全屏。在 Steam Deck 的游戏模式下请保持关闭：Steam 已经全屏显示窗口。",
                        "es": "Pantalla completa sin bordes. En una Steam Deck en Modo Juego déjalo desactivado: Steam ya "
                              "muestra la ventana a pantalla completa.",
                        "pt-br": "Tela cheia sem bordas. Num Steam Deck no Modo Jogo deixe desligado: o Steam já mostra "
                                 "a janela em tela cheia.",
                        "fr": "Plein écran sans bordure. Sur un Steam Deck en mode Jeu, laissez-le désactivé : Steam "
                              "affiche déjà la fenêtre en plein écran.",
                        "it": "Schermo intero senza bordi. Su uno Steam Deck in Modalità Gioco lascialo spento: Steam "
                              "mostra già la finestra a schermo intero.",
                        "de": "Randloses Vollbild. Auf einem Steam Deck im Spielmodus aus lassen: Steam zeigt das "
                              "Fenster schon als Vollbild."},
    "deck_sets": {"en": "What they set:", "zh": "包含：", "es": "Qué ajustan:", "pt-br": "O que definem:",
                  "fr": "Ce qu'ils règlent :", "it": "Cosa impostano:", "de": "Was sie setzen:"},
    # [deckarg] the last start was "bash GT5/play.sh deck" (settings_menu.started_with_deck reads play.sh's note)
    "deck_by_arg": {"en": "On (play.sh deck)", "zh": "开（play.sh deck）", "es": "Sí (play.sh deck)",
                    "pt-br": "Ligado (play.sh deck)", "fr": "Oui (play.sh deck)", "it": "Sì (play.sh deck)",
                    "de": "An (play.sh deck)"},
    "deck_arg": {"en": "The Steam Deck settings were on at the last start, which was bash GT5/play.sh deck: that turns "
                       "them on whatever the Steam Deck settings row says, and rows you set nothing for show the Deck's "
                       "values. A start with bash GT5/play.sh follows the row.",
                 "zh": "上次启动时 Steam Deck 设置是开启的，因为用的是 bash GT5/play.sh deck：无论“Steam Deck 设置”一项"
                       "如何设置，它都会开启这些设置；你没有设置的项显示 Deck 的值。用 bash GT5/play.sh 启动时以该项为准。",
                 "es": "Los Ajustes de Steam Deck estaban activos en el último inicio, que fue con bash GT5/play.sh deck: "
                       "así se activan diga lo que diga la fila Ajustes de Steam Deck, y las filas que no has fijado "
                       "muestran los valores de la Deck. Un inicio con bash GT5/play.sh sigue la fila.",
                 "pt-br": "As Configurações do Steam Deck estavam ligadas no último início, que foi com bash GT5/play.sh "
                          "deck: assim elas ligam não importa o que diga a linha Configurações do Steam Deck, e as linhas "
                          "que você não definiu mostram os valores do Deck. Um início com bash GT5/play.sh segue a linha.",
                 "fr": "Les Réglages Steam Deck étaient actifs au dernier lancement, fait avec bash GT5/play.sh deck : "
                       "ainsi ils s'activent quoi que dise la ligne Réglages Steam Deck, et les lignes que vous n'avez pas "
                       "réglées montrent les valeurs du Deck. Un lancement avec bash GT5/play.sh suit la ligne.",
                 "it": "Le Impostazioni Steam Deck erano attive all'ultimo avvio, fatto con bash GT5/play.sh deck: così si "
                       "attivano qualunque cosa dica la riga Impostazioni Steam Deck, e le righe che non hai impostato "
                       "mostrano i valori del Deck. Un avvio con bash GT5/play.sh segue la riga.",
                 "de": "Die Steam-Deck-Einstellungen waren beim letzten Start an, der mit bash GT5/play.sh deck war: so "
                       "sind sie an, egal was die Zeile Steam-Deck-Einstellungen sagt, und Zeilen, die du nicht gesetzt "
                       "hast, zeigen die Werte des Decks. Ein Start mit bash GT5/play.sh folgt der Zeile."},
    "rb": {"en": "Brightness readings without waiting", "zh": "亮度读取不等待", "es": "Lecturas de brillo sin esperar",
           "pt-br": "Leituras de brilho sem esperar", "fr": "Mesures de luminosité sans attente",
           "it": "Letture della luminosità senza attesa", "de": "Helligkeitsmessung ohne Warten"},
    "rb_help": {"en": "Each frame the game reads a small sample of the picture to set its exposure. Without waiting, "
                      "the sample arrives a frame or two later instead of the game waiting for the graphics card each "
                      "time, as on Windows, where it is on by default. On a Steam Deck it gave about 14 % more frames a "
                      "second on the starting grid, and the brightness looked the same (AlexWooz, GitHub #44). The "
                      "Steam Deck settings turn it on.",
                "zh": "游戏每帧读取画面的一小块样本来调整曝光。不等待时，样本晚一两帧到达，游戏不必每次都等显卡，"
                      "与 Windows 相同（Windows 上默认开启）。在 Steam Deck 上，起跑线上的帧率提高约 14%，亮度看起来一样"
                      "（AlexWooz，GitHub #44）。Steam Deck 设置会打开它。",
                "es": "En cada imagen el juego lee una pequeña muestra de la imagen para ajustar la exposición. Sin "
                      "esperar, la muestra llega una o dos imágenes más tarde en lugar de que el juego espere cada vez a "
                      "la tarjeta gráfica, como en Windows, donde está activado por defecto. En una Steam Deck dio un 14 % "
                      "más de imágenes por segundo en la parrilla de salida, y el brillo se veía igual (AlexWooz, GitHub "
                      "#44). Los Ajustes de Steam Deck lo activan.",
                "pt-br": "A cada quadro o jogo lê uma pequena amostra da imagem para ajustar a exposição. Sem esperar, "
                         "a amostra chega um ou dois quadros depois, em vez de o jogo esperar a placa de vídeo toda vez, "
                         "como no Windows, onde vem ligado por padrão. Num Steam Deck deu cerca de 14 % mais quadros por "
                         "segundo no grid de largada, e o brilho parecia o mesmo (AlexWooz, GitHub #44). As "
                         "Configurações do Steam Deck ligam isso.",
                "fr": "À chaque image, le jeu lit un petit échantillon de l'image pour régler l'exposition. Sans "
                      "attente, l'échantillon arrive une ou deux images plus tard au lieu que le jeu attende la carte "
                      "graphique à chaque fois, comme sous Windows, où c'est activé par défaut. Sur un Steam Deck, cela "
                      "a donné environ 14 % d'images par seconde en plus sur la grille de départ, et la luminosité "
                      "semblait la même (AlexWooz, GitHub #44). Les Réglages Steam Deck l'activent.",
                "it": "A ogni fotogramma il gioco legge un piccolo campione dell'immagine per regolare l'esposizione. "
                      "Senza attesa, il campione arriva uno o due fotogrammi dopo invece di far aspettare ogni volta la "
                      "scheda grafica, come su Windows, dove è attivo di serie. Su uno Steam Deck ha dato circa il 14 % "
                      "di fotogrammi al secondo in più sulla griglia di partenza, e la luminosità sembrava la stessa "
                      "(AlexWooz, GitHub #44). Le Impostazioni Steam Deck lo attivano.",
                "de": "Jedes Bild liest das Spiel eine kleine Probe des Bildes, um die Belichtung einzustellen. Ohne "
                      "Warten kommt die Probe ein, zwei Bilder später an, statt dass das Spiel jedes Mal auf die "
                      "Grafikkarte wartet, wie unter Windows, wo es standardmäßig an ist. Auf einem Steam Deck gab es "
                      "in der Startaufstellung etwa 14 % mehr Bilder pro Sekunde, und die Helligkeit sah gleich aus "
                      "(AlexWooz, GitHub #44). Die Steam-Deck-Einstellungen schalten es ein."},
    "pool": {"en": "Reuse graphics memory (image pool)", "zh": "重复使用显存（图像池）",
             "es": "Reutilizar memoria gráfica (reserva de imágenes)", "pt-br": "Reutilizar memória gráfica (pool de imagens)",
             "fr": "Réutiliser la mémoire graphique (réserve d'images)", "it": "Riusa la memoria grafica (pool di immagini)",
             "de": "Grafikspeicher wiederverwenden (Bild-Pool)"},
    "pool_help": {"en": "On by default on Windows. On Linux one player measured about a quarter more frames a second "
                        "with it (AMD card, RADV driver), and also saw short flickers that are not explained yet, so "
                        "it stays off unless you turn it on. If you try it, a note on GitHub #99 helps.",
                  "zh": "在 Windows 上默认开启。在 Linux 上，一位玩家测得帧率提高约四分之一（AMD 显卡，RADV 驱动），"
                        "但也看到了尚未查明原因的短暂闪烁，因此默认关闭，需要你自己打开。如果你试用了，请在 GitHub #99 留言。",
                  "es": "Activado por defecto en Windows. En Linux un jugador midió alrededor de un cuarto más de imágenes "
                        "por segundo (tarjeta AMD, controlador RADV) y también vio parpadeos breves aún sin explicar, así "
                        "que sigue desactivado salvo que lo actives. Si lo pruebas, una nota en GitHub #99 ayuda.",
                  "pt-br": "Ligado por padrão no Windows. No Linux um jogador mediu cerca de um quarto a mais de quadros "
                           "por segundo (placa AMD, driver RADV) e também viu piscadas curtas ainda sem explicação, então "
                           "fica desligado a menos que você ligue. Se testar, um comentário no GitHub #99 ajuda.",
                  "fr": "Activé par défaut sous Windows. Sous Linux, un joueur a mesuré environ un quart d'images par "
                        "seconde en plus (carte AMD, pilote RADV) et a aussi vu de brefs scintillements pas encore "
                        "expliqués : il reste désactivé sauf si vous l'activez. Si vous l'essayez, un mot sur GitHub #99 aide.",
                  "it": "Attivo di serie su Windows. Su Linux un giocatore ha misurato circa un quarto di fotogrammi al "
                        "secondo in più (scheda AMD, driver RADV) e ha visto anche brevi sfarfallii non ancora spiegati, "
                        "quindi resta spento a meno che tu non lo accenda. Se lo provi, una nota su GitHub #99 aiuta.",
                  "de": "Unter Windows standardmäßig an. Unter Linux hat ein Spieler damit etwa ein Viertel mehr Bilder "
                        "pro Sekunde gemessen (AMD-Karte, RADV-Treiber) und auch kurzes Flackern gesehen, das noch nicht "
                        "erklärt ist; darum bleibt es aus, bis du es einschaltest. Wenn du es probierst, hilft ein "
                        "Hinweis auf GitHub #99."},
    "shaders_help": {"en": "In the background (play.sh's choice): a new car or track doesn't stop the game while its "
                           "shaders are built, but an object can be missing for its first few frames.",
                     "zh": "后台（play.sh 的选择）：新车或新赛道的着色器生成时游戏不会停顿，但物体在最初几帧可能缺失。",
                     "es": "En segundo plano (lo que elige play.sh): un coche o circuito nuevo no detiene el juego "
                           "mientras se crean sus sombreadores, pero un objeto puede faltar en sus primeros fotogramas.",
                     "pt-br": "Em segundo plano (a escolha do play.sh): um carro ou pista novo não para o jogo enquanto "
                              "os shaders são criados, mas um objeto pode faltar nos primeiros quadros.",
                     "fr": "En arrière-plan (le choix de play.sh) : une nouvelle voiture ou piste n'arrête pas le jeu "
                           "pendant la création de ses shaders, mais un objet peut manquer quelques images.",
                     "it": "In background (la scelta di play.sh): un'auto o un tracciato nuovo non ferma il gioco mentre "
                           "si creano gli shader, ma un oggetto può mancare per i primi fotogrammi.",
                     "de": "Im Hintergrund (die Wahl von play.sh): ein neues Auto oder eine neue Strecke hält das Spiel "
                           "nicht an, während ihre Shader entstehen, aber ein Objekt kann die ersten Bilder fehlen."},
}
# The Deck's graphics clock, a Steam setting (AlexWooz, GitHub #44: a race is limited by the processor, and on the
# 15 W chip a lower graphics clock leaves the processor more of it; 1100 MHz ran as fast as 1600 or a little faster).
DECK_GPU = {
    "en": " Also try Quick Access > Performance > Manual GPU Clock at 1100 MHz: in a race the processor is the limit, "
          "and a lower graphics clock leaves it more of the Deck's power (measured by AlexWooz).",
    "zh": "也可以试试 快速访问 > 性能 > 手动 GPU 时钟 设为 1100 MHz：比赛中瓶颈在处理器，较低的显卡频率能把 Deck "
          "更多的电量留给处理器（AlexWooz 实测）。",
    "es": " Prueba también Acceso rápido > Rendimiento > Reloj de GPU manual a 1100 MHz: en carrera el límite es el "
          "procesador, y un reloj gráfico más bajo le deja más energía de la Deck (lo midió AlexWooz).",
    "pt-br": " Experimente também Acesso rápido > Desempenho > Clock manual da GPU em 1100 MHz: na corrida o limite é o "
             "processador, e um clock gráfico menor deixa mais energia do Deck para ele (medido por AlexWooz).",
    "fr": " Essayez aussi Accès rapide > Performances > Fréquence GPU manuelle à 1100 MHz : en course, le processeur est "
          "la limite, et une fréquence graphique plus basse lui laisse plus de l'énergie du Deck (mesuré par AlexWooz).",
    "it": " Prova anche Accesso rapido > Prestazioni > Clock GPU manuale a 1100 MHz: in gara il limite è il processore, "
          "e un clock grafico più basso gli lascia più energia del Deck (misurato da AlexWooz).",
    "de": " Probiere auch Schnellzugriff > Leistung > Manueller GPU-Takt auf 1100 MHz: im Rennen ist der Prozessor die "
          "Grenze, und ein niedrigerer Grafiktakt lässt ihm mehr von der Energie des Decks (gemessen von AlexWooz).",
}
for _code, _text in DECK_GPU.items():
    UI["deck_help"][_code] += _text


def T(texts, key):
    """(English, Chinese) of a launcher text key."""
    en, zh = texts.get(key, ("", "", 0))[:2]
    return {"en": en, "zh": zh} if zh else {"en": en}


def read(path):
    with open(path, encoding="utf-8-sig") as f:
        return f.read()


# ---- the launcher's page layout ---------------------------------------------------------------------------------

def page_positions(src, methods):
    """A sort key for any launcher line: the line itself inside a Build<Page>Page method, or (the call site of the
    helper method holding it, the line) when a helper adds rows for a page (WlookShadowRows, AddGripRows ...).
    Returns pos(line) -> (page or None, key tuple)."""
    import settings_inventory as inv
    lines = src.split("\n")
    calls = {}
    for n, line in enumerate(lines, 1):
        for m in re.finditer(r"\b([A-Z]\w+)\s*\(", line):
            calls.setdefault(m.group(1), []).append(n)
    memo = {}

    def pos(line, depth=0):
        meth = inv.method_at(methods, line)
        if meth is None or depth > 8:
            return None, (line,)
        mm = re.match(r"Build(\w+)Page$", meth)
        if mm:
            return mm.group(1), (line,)
        if meth not in memo:
            memo[meth] = (None, (line,))
            for c in calls.get(meth, []):
                cm = inv.method_at(methods, c)
                if cm and cm != meth:
                    memo[meth] = pos(c, depth + 1)
                    break
        page, key = memo[meth]
        return page, key + (line,)
    return pos


def headings(src, texts, pos):
    """[(page, sort key, level, text)] of AddHeading(p, T.Get("k")) and the bold sub-headings (a Label in bold)."""
    out = []
    for n, line in enumerate(src.split("\n"), 1):
        m = re.search(r'AddHeading\(p, T\.Get\("([^"]+)"\)', line)
        lvl = 1
        if not m:
            m = re.search(r'new Label \{ Text = T\.Get\("([^"]+)"\), Font = Look\.F\([\d.]+f, FontStyle\.Bold\)', line)
            lvl = 2
        if m and m.group(1) in texts:
            page, key = pos(n)
            if page:
                out.append((page, key, lvl, T(texts, m.group(1))))
    return out


# ---- choices the launcher computes -------------------------------------------------------------------------------

def method_body(src, sig):
    i = src.find(sig)
    if i < 0:
        return ""
    j = src.find("\n        }\n", i)
    return src[i:j if j > 0 else len(src)]


def ints_in(text):
    return [int(x.replace(" ", "")) for x in re.findall(r"-\s*\d+|\d+", text)]


def computed_choices(key, row, src, texts):
    """Choices of a list the launcher builds in code, as the launcher builds them (None: use what was parsed; a
    string: the program makes them where it runs, e.g. this PC's network addresses)."""
    cf = row.get("choices_from", "")
    name = cf.split(" ")[0] if cf else ""
    game = {"value": "", "label": T(texts, "cockpit.game")}
    if name == "CockpitChoices":
        inner = re.search(r"\{(.*)\}\s*,\s*(\S+)\s*,\s*(\S+)\s*\)", cf)
        if inner:
            plus, minus = inner.group(2), inner.group(3)
            out = [game]
            for v in ints_in(inner.group(1)):
                out.append({"value": str(v), "label": T(texts, plus if v > 0 else minus), "arg": abs(v)})
            return out
    if name in ("ChasePct", "c.ToArray"):
        body = method_body(src, "Choice[] ChasePct()" if name == "ChasePct" else "int AddGripRows(")
        m = re.search(r"new\[\] \{([^}]*)\}", body)
        if m:
            return [game] + [{"value": str(v), "label": {"en": "%d %%" % v}} for v in ints_in(m.group(1))]
    if name == "WindowSizes":
        body = method_body(src, "static Choice[] WindowSizes()")
        out = [{"value": "", "label": T(texts, "size.default")}]
        sizes = re.findall(r'new\[\] \{ "(\d+)", "(\d+)", "([^"]*)" \}', body)
        # The Steam Deck's screen, which the launcher (Windows) has no reason to list
        sizes.insert(1, ("1280", "800", " (Steam Deck)"))
        for w, h, extra in sizes:
            out.append({"value": "%sx%s" % (w, h), "label": {"en": "%s x %s%s" % (w, h, extra)}})
        return out
    if name == "ffb.ToArray" and key == "PS3_WHEEL_FFB":
        return [{"value": "", "label": T(texts, "size.default")}] + \
               [{"value": str(v), "label": {"en": "%d%%" % v}} for v in range(100, -1, -10)]
    if name == "LanAddressChoices":
        return "lan_addresses"
    if name == "uiLangs.ToArray":
        return "ui_langs"
    return None


def literal_choices(row):
    out, seen = [], set()
    for c in row.get("choices", []):
        v = c.get("value") or ""
        if v in seen:          # a list made one of two ways (LD_SHADERS: ShadersBgDefault): the first one
            continue
        seen.add(v)
        lab = c.get("label") or ""
        if re.search(r"[\s\[\]()+]", v) or re.search(r"\b(ToString|T\.Get)\b|\[ \d \]", lab):
            continue
        label = {"en": lab}
        if c.get("label_zh"):
            label["zh"] = c["label_zh"]
        out.append({"value": v, "label": label})
    return out


# ---- play.sh -----------------------------------------------------------------------------------------------------

def play_sh():
    """(the values play.sh exports before it reads settings.sh, its Steam Deck block's values)."""
    text = read(PLAY_SH)
    head = text.split('. "$HERE/settings.sh"')[0]
    starts = {}
    for m in re.finditer(r"^export ([A-Z][A-Z0-9_]*)=(\S*)\s*$", head, re.M):
        v = m.group(2)
        if "$" in v:          # a path in the install (PS3_VFS_ROOT ...): not a setting a player picks
            continue
        starts[m.group(1)] = v.strip('"')
    deck = {}
    block = re.search(r'GT5_PRESET:-\}" = deck \]; then(.*?)\nfi\n', text, re.S)
    if block:
        code = "\n".join(l for l in block.group(1).split("\n") if not l.lstrip().startswith("#"))
        for m in re.finditer(r"\bdeck ([A-Z][A-Z0-9_]*) (\S+?)(?:;|\s|$)", code):
            deck[m.group(1)] = m.group(2)
    return starts, deck


# ---- the whole table ---------------------------------------------------------------------------------------------

def verdict(key, v):
    """(linux, reason) from renderer_parity's verdict, with OVERRIDES."""
    if key in OVERRIDES:
        return OVERRIDES[key]
    lin = v["linux"]
    if lin == "has":
        return "yes", ""
    if lin.startswith("build option GT5_LINUX_DETAIL"):
        return "detail", ""
    if lin.startswith("build option GT5_PPU_NATIVE"):
        return "native", ""
    if lin == "launcher only":
        return "no", "launcher"
    dx_only = v["dx12"] == "has" and not v["vkwin"].startswith("has")
    return "no", "dx12" if dx_only else "windows"


def build(rt=None):
    import settings_inventory as inv
    import renderer_parity as rp
    rt = inv.find_runtime(rt)
    keys, _, _ = inv.collect(rt, os.path.join(GT5, "play.bat"))
    lists, wraps = rp.build_lists(rt), rp.wrap_files()
    src = read(LAUNCHER)
    toks = inv.tokens(src, False)
    texts = inv.launcher_texts(toks)
    methods = inv.launcher_methods(src)
    pos = page_positions(src, methods)
    starts, deck = play_sh()

    entries = {}      # page -> [(sort key, item)]
    for page, key_t, lvl, text in headings(src, texts, pos):
        entries.setdefault(page, []).append((key_t, {"heading": text, "level": lvl}))
    for key, row in inv.launcher_rows(src, toks, texts):
        page, key_t = pos(row["line"])
        if page is None:
            continue
        k = keys.get(key)
        if k is None:
            continue
        lin, why = verdict(key, rp.verdicts(key, k, lists, rt, wraps))
        item = {"key": key, "kind": {"list": "list", "tick box": "tick", "number": "number", "text": "text"}[row["kind"]],
                "label": {"en": row.get("label") or key}, "linux": lin}
        if row.get("label_zh"):
            item["label"]["zh"] = row["label_zh"]
        if row.get("help"):
            item["help"] = {"en": row["help"]}
            if row.get("help_zh"):
                item["help"]["zh"] = row["help_zh"]
        if why:
            item["why"] = why
        if key in starts:
            item["start"] = starts[key]
        if item["kind"] == "list":
            ch = computed_choices(key, row, src, texts) if row.get("computed") else None
            if isinstance(ch, str):
                item["choices_from"] = ch
                ch = []
            item["choices"] = ch if ch is not None else literal_choices(row)
        elif item["kind"] == "tick":
            item["on"] = row.get("on_value") or "1"
        elif item["kind"] == "number":
            for f in ("min", "max", "step", "default", "decimals", "unit"):
                if row.get(f) is not None:
                    item[f] = row[f]
        elif item["kind"] == "text":
            item["max"] = row.get("max_chars") or 240
            if key in ("GT5_LAN_PASSWORD", "GT5_DISCORD_APP"):     # AddText(..., plain: true)
                item["plain"] = True
        entries.setdefault(page, []).append((key_t, item))

    pages, lang_row = [], []
    for page, nav in PAGES:
        items = [it for _, it in sorted(entries.get(page, []), key=lambda e: e[0])]
        # the page's own first heading is its title
        if items and "heading" in items[0] and items[0]["level"] == 1:
            items = items[1:]
        # this program's language goes on the Linux page
        for it in items:
            if it.get("key") == "GT5_LAUNCHER_LANG":
                it["label"] = {"ui": "language"}
                lang_row.append(it)
        items = [it for it in items if it.get("key") != "GT5_LAUNCHER_LANG"]
        # a heading of the launcher's windows and buttons (no setting rows under it) has nothing to head here
        kept = []
        for i, it in enumerate(items):
            if "heading" in it and page == "Mods":     # its headings are the mod and save windows', none a row's
                continue
            if "heading" in it:
                nxt = next((x for x in items[i + 1:] if "key" in x or ("heading" in x and x["level"] <= it["level"])),
                           None)
                if nxt is None or "key" not in nxt:
                    continue
            kept.append(it)
        if any("key" in it for it in kept):
            pages.append({"id": page.lower(), "title": T(texts, nav), "items": kept})

    # The Linux page: this program's language, what only the Linux build has, and the Steam Deck settings.
    shaders_choices = [{"value": "1", "label": T(texts, "shaders.bg")}, {"value": "0", "label": T(texts, "shaders.wait")}]
    linux_items = lang_row + [
        {"key": "GT5_PRESET", "kind": "list", "label": {"ui": "deck_label"}, "help": {"ui": "deck_help"}, "linux": "yes",
         "choices": [{"value": "", "label": {"ui": "off"}}, {"value": "deck", "label": {"ui": "on"}}], "deck": True},
        {"key": "PS3RECOMP_VK_FULLSCREEN", "kind": "tick", "on": "1", "label": {"ui": "fullscreen"},
         "help": {"ui": "fullscreen_help"}, "linux": "yes"},
        {"key": "PS3RECOMP_VK_ASYNC_SHADERS", "kind": "list", "label": T(texts, "shaders"), "help": {"ui": "shaders_help"},
         "linux": "yes", "choices": shaders_choices, "start": starts.get("PS3RECOMP_VK_ASYNC_SHADERS", "1")},
        {"key": "VK_RB_ASYNC", "kind": "tick", "on": "1", "label": {"ui": "rb"}, "help": {"ui": "rb_help"},
         "linux": "yes"},
        {"key": "VK_IMAGE_POOL", "kind": "list", "label": {"ui": "pool"}, "help": {"ui": "pool_help"}, "linux": "yes",
         "choices": [{"value": "", "label": {"ui": "off"}}, {"value": "1", "label": {"ui": "on"}}]},
    ]
    pages.insert(0, {"id": "linux", "title": {"ui": "linux_page"}, "items": linux_items})

    ladder = None
    m = re.search(r'static readonly string\[\] DetailSteps = \{([^}]*)\};', src)
    t = re.search(r"static readonly string\[\]\[\] DetailTable =\s*\{(.*?)\n        \};", src, re.S)
    if m and t:
        steps = re.findall(r'"([^"]*)"', m.group(1))
        rows = [re.findall(r'"([^"]*)"', r) for r in re.findall(r"new\[\] \{([^}]*)\}", t.group(1))]
        ladder = {"key": "GT5_DETAIL", "steps": steps, "table": rows}

    return {
        "format": 1,
        "made_by": "GT5/scripts/linux_settings_gen.py from share_docs/launcher/GT5Launcher.cs, the game's code and "
                   "GT5/play.sh. Don't edit: run it again.",
        "langs": [list(x) for x in LANGS],
        "ui": UI,
        "pages": pages,
        "detail_ladder": ladder,
        "play_sh": starts,
        "deck": deck,
    }


def dumps(table):
    return json.dumps(table, ensure_ascii=False, indent=1, sort_keys=True) + "\n"


def check(rt=None):
    """"" when GT5/linux/settings_pages.json is what the sources make now, else a few words on what differs."""
    want = dumps(build(rt))
    try:
        have = read(OUT)
    except OSError:
        return "the file is missing"
    if have.replace("\r\n", "\n") == want:
        return ""
    try:
        a, b = json.loads(have), json.loads(want)
        ka = {it["key"] for p in a["pages"] for it in p["items"] if "key" in it}
        kb = {it["key"] for p in b["pages"] for it in p["items"] if "key" in it}
        if ka != kb:
            return "rows added: %s; gone: %s" % (", ".join(sorted(kb - ka)) or "none", ", ".join(sorted(ka - kb)) or "none")
    except (ValueError, KeyError):
        pass
    return "texts, choices or verdicts changed"


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--runtime")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args(argv)
    if a.check:
        why = check(a.runtime)
        print("settings_pages.json: " + ("current" if not why else "OUT OF DATE (%s): run linux_settings_gen.py" % why))
        return 1 if why else 0
    table = build(a.runtime)
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(dumps(table))
    n = sum(1 for p in table["pages"] for it in p["items"] if "key" in it)
    print("%d pages, %d rows -> %s" % (len(table["pages"]), n, os.path.relpath(OUT, DEV)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
