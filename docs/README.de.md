# GT5 Recomp (Deutsch)

Diese Seite übersetzt den Anfang der [englischen README](../README.md). Die englischen Seiten sind maßgeblich und
aktueller; die Links unten führen dorthin. Launcher und F1-Menü im Spiel sind auf Deutsch; das
Installationsprogramm ist auf Englisch.

Eine inoffizielle PC-Portierung von **Gran Turismo 5** (PS3), die auf deinem PC aus deiner eigenen Kopie des
Spiels gebaut wird. Sie läuft unter Windows 10 und 11, und es gibt eine native [Linux-Version](LINUX.md). Nicht zu
verwechseln mit [Project Tourline 5](https://github.com/mathewdouglas/Project-Tourline-5), einer anderen
GT5-Portierung, oder mit den Portierungen von GT5 Prologue.

<a id="master-mod"></a>

## Der GT5 Master Mod funktioniert

Der [GT5 Master Mod](https://gt5mm.gt-mod.site/) (von Nenkai und ddm) läuft auf der europäischen und der nordamerikanischen Kopie. Im
Launcher: **Mods** > **Entdecken** > **GT5 Master Mod** > **Installieren**. Dieser eine Knopf bringt das Spiel auf
Update 2.11, lädt den neuesten Master Mod von dessen eigener Seite und baut das Spiel neu. [Mehr (auf Englisch)](GAME-VERSIONS.md#game-mods)

<a id="what-this-is"></a>

## Was es ist, und was nicht

**Es ist eine statische Rekompilierung.** Der Code des Spiels wird einmal, auf deinem PC, in ein Windows-Programm
übersetzt:

- Der Code des PS3-Hauptprozessors (PowerPC) wird in C++ übersetzt, der Code der Hilfsprozessoren (der SPUs) in C,
  mit den Werkzeugen von [ps3recomp](https://github.com/sp00nznet/ps3recomp). Clang kompiliert das dann für deinen
  x64-Prozessor.
- Alles um das Spiel herum ist für den PC neu geschrieben: die Systembibliotheken der PS3, ihr Grafikchip (mit
  Direct3D 12 oder Vulkan), Ton, Controller, Dateien und Spielstände. Die PS3-Firmware wird nicht gebraucht.
- Kein Emulator führt das Spiel aus. `gt5.exe` ist das Spiel, kompiliert. Ein kleiner Teil bleibt ein Interpreter:
  Hilfsprozessor-Code, den die Übersetzung nicht im Voraus gefunden hat, wird Schritt für Schritt ausgeführt. Das
  Log des Spiels zählt jeden solchen Schritt; in den hier geprüften Läufen blieb die Zahl bei null.

**Wo RPCS3 vorkommt** (der PS3-Emulator), nur an diesen Stellen:

- Bei der Installation liest das eigene Werkzeug der Portierung Sonys Entschlüsselungsschlüssel aus zwei
  öffentlichen Dateien des RPCS3-Quellcodes auf GitHub, in einer festen Version, geprüft über SHA-256. Dieses
  Repository enthält keine Schlüssel.
- Die Community-Patches von RPCS3 (`patch.yml`) können auf der Seite **Mods** des Launchers zu Mods werden, wenn
  du das möchtest.
- RPCS3 wurde gelesen, um zu verstehen, wie sich die PS3 verhält; sein Code wird nicht übernommen.
- Spielstände aus RPCS3 können kopiert werden ([Spielstände](FAQ.md#saves)).

**Was es nicht ist.**

- Nicht das Spiel. Du brauchst einen Dump deiner eigenen Disc; das Spiel wird daraus auf deinem PC gebaut, und was
  gebaut wird, darf nie weitergegeben werden. Ein Download, in dem das Spiel schon steckt (auf Telegram, Bilibili,
  Baidu, Yandex oder sonst wo), stammt nicht von diesem Projekt.
- Nicht vollständig. Fast das ganze Spiel funktioniert, aber auf vielen PCs hält der Prozessor Rennen unter 60 Bildern
  pro Sekunde.
- Nicht von oder mit Sony oder Polyphony Digital gemacht.

<a id="what-you-need"></a>

## Was du brauchst

- **Windows 10 oder 11, 64 Bit**, oder ein 64-Bit-Linux.
- **Einen Dump deiner eigenen GT5-Disc**: Europa (BCES00569), Nordamerika (BCUS98114) oder Asien (BCAS20108), als
  Ordner mit `PS3_GAME` darin oder als entschlüsselte `.iso`. Die Disc-Version 1.00 genügt: Updates bis 2.17 und
  der GT5 Master Mod kommen später über den Launcher dazu
  ([was auf welcher Kopie läuft](COMPATIBILITY.md#game-copies)).
- **Einen 64-Bit-Prozessor mit SSE4.2** (Intel ab 2008, AMD ab 2011).
- **Eine Grafikkarte mit Direct3D 12** (oder Vulkan).
- **Mindestens 8 GB Arbeitsspeicher**; mit 16 GB geht der erste Build schneller.
- **Etwa 25 GB freien Platz** auf dem Ziellaufwerk.
- **Eine Internetverbindung** für die Installation: etwa 1,5 GB Build-Werkzeuge und der Code der Portierung.

<a id="how-long"></a>

## Wie lange es dauert

Beim ersten Mal etwa eine Stunde auf einem aktuellen Desktop-PC, länger auf einem Laptop oder einem älteren
4-Kern-Prozessor. Das Installationsprogramm schätzt die Zeit für deinen PC und zeigt sie bei jedem Schritt. Updates
bauen nur neu, was sich geändert hat: oft ein paar Minuten.

<a id="install"></a>

## In drei Schritten installieren

1. Lade **[GT5-Installer.bat](https://github.com/MormonFTP-hub/gt5-recomp/releases/latest/download/GT5-Installer.bat)**
   von der [Release-Seite](https://github.com/MormonFTP-hub/gt5-recomp/releases) herunter und doppelklicke darauf.
   Wenn Windows vor einer heruntergeladenen Datei warnt, wähle **Weitere Informationen** und dann
   **Trotzdem ausführen**.
2. Wähle dein Spiel (den Ordner deines Dumps mit `PS3_GAME` darin, oder eine `.iso`) und einen Zielordner, lies die
   Lizenzzeile über **Install** und klicke auf **Install**.
3. Wenn es fertig ist, doppelklicke auf dem Desktop auf **Gran Turismo 5 (PC)** und klicke auf **Spielen**.

Dieses Repository und [RecompLauncher](https://recomplauncher.com/game/gt5-recomp) sind die einzigen offiziellen
Quellen.

<a id="will-it-run"></a>

## Läuft es auf meinem PC?

Fast jeder Windows-PC der letzten zehn Jahre mit einer DirectX-12-Grafikkarte kann das Spiel bauen und starten.
Rennen sind etwas anderes: Im Rennen bestimmt der **Prozessor** das Tempo, nicht die Grafikkarte, und ein volles
Feld mit 16 Autos ist der schwerste Fall. Was Spieler berichtet haben:

- Mit einem älteren 6-Kern-Prozessor läuft ein Rennen mit 16 Autos mit **etwa 30 bis 35** Bildern pro Sekunde bei
  den Einstellungen des Spiels, und mit etwa 55 bei leichteren Einstellungen. Mit 8 oder weniger Gegnern hält es
  meist 60.
- Mit einem aktuellen 8-Kern-Prozessor oder einem schnellen 6-Kerner laufen Rennen mit 45 bis 60 und brechen am
  Start ein.
- Mit einem 4-Kern-Prozessor oder einem Laptop sind heute im Rennen deutlich unter 30 zu erwarten.
- Das **Steam Deck** fährt mit seinen eigenen Einstellungen mit knapp 60; mit denen des Spiels kommt es auf etwa 33.

[`check-my-pc.ps1`](https://github.com/MormonFTP-hub/gt5-recomp/raw/main/check-my-pc.ps1) prüft deinen PC vor der
Installation und sagt in einfachen Worten (auf Englisch), was du erwarten kannst: Rechtsklick > **Mit PowerShell
ausführen**. Es installiert und ändert nichts und nutzt kein Internet. Details und die ganze Tabelle:
[Will it run on my PC?](WILL-IT-RUN.md)

<a id="is-it-safe"></a>

## Ist es sicher?

Das Installationsprogramm ist eine Textdatei, die du vor dem Start lesen kannst. Es lädt den Code dieses Projekts
und quelloffene Build-Werkzeuge von den Orten aus [dieser Liste](SAFETY.md#downloads), prüft jeden Download gegen
eine Prüfsumme, die in den Skripten steht, und baut das Spiel aus deiner Disc. Alles landet in einem Ordner, den du
wählst. Es installiert nichts in Windows und verlangt keine Administratorrechte.

- Windows kann **„Der Computer wurde durch Windows geschützt"** zeigen, weil die Datei nicht signiert ist:
  **Weitere Informationen** > **Trotzdem ausführen**.
- Ein Virenschutz kann den Build oder das Spiel stoppen, weil `gt5.exe` auf deinem PC entsteht und kein anderer PC
  genau diese Datei hat. Gib den Installationsordner frei (nicht das ganze Laufwerk) und klicke auf **Try again**.
  Schalte den Virenschutz nicht ab.
- Kopien, in denen das Spiel schon steckt, stammen nicht von diesem Projekt, können alles Mögliche enthalten und
  lassen sich nicht aktualisieren. Mehr: [Is it safe?](SAFETY.md)

<a id="help"></a>

## Hilfe

- Zuerst: [Fragen und Antworten](FAQ.md) und die [bekannten Probleme](../STATUS.md#known-problems).
- Fragen: der [Workshop-Discord](https://discord.gg/xvhGcuD7Kk) (#gt5-help).
- Ein Problem melden: das [Formular](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=2-problem.yml),
  mit der `.zip` aus Launcher > **?** > **Bericht speichern** (dein Benutzername und deine Ordner
  werden daraus entfernt).
