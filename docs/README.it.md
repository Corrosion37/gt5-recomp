# GT5 Recomp (italiano)

Questa pagina traduce l'inizio del [README in inglese](../README.md). Le pagine in inglese sono quelle di
riferimento e sono più aggiornate; i link qui sotto portano lì. Il launcher e il menu F1 del gioco sono in
italiano; il programma di installazione è in inglese.

Un port non ufficiale di **Gran Turismo 5** (PS3) per PC, compilato sul tuo PC a partire dalla tua copia del gioco.
Funziona su Windows 10 e 11, e c'è una versione nativa per [Linux](LINUX.md). Da non confondere con
[Project Tourline 5](https://github.com/mathewdouglas/Project-Tourline-5), un altro port di GT5, né con i port di
GT5 Prologue.

<a id="master-mod"></a>

## Il GT5 Master Mod funziona

Il [GT5 Master Mod](https://gt5mm.gt-mod.site/) (di Nenkai e ddm) è supportato sulle copie europea e nordamericana. Nel launcher:
**Mod** > **Sfoglia** > **GT5 Master Mod** > **Installa**. Quel pulsante porta il gioco all'aggiornamento 2.11, scarica il
Master Mod più recente dal suo sito e ricompila il gioco. [Altro (in inglese)](GAME-VERSIONS.md#game-mods)

<a id="what-this-is"></a>

## Che cos'è, e che cosa non è

**È una ricompilazione statica.** Il codice del gioco viene tradotto una volta, sul tuo PC, in un programma Windows:

- Il codice del processore principale della PS3 (PowerPC) viene tradotto in C++, e quello dei processori ausiliari
  (le SPU) in C, dagli strumenti di [ps3recomp](https://github.com/sp00nznet/ps3recomp). Poi Clang compila tutto
  per il tuo processore x64.
- Tutto ciò che sta intorno al gioco è riscritto per PC: le librerie di sistema della PS3, il suo chip grafico
  (con Direct3D 12 o Vulkan), l'audio, i controller, i file e i salvataggi. Il firmware della PS3 non serve.
- Nessun emulatore fa girare il gioco. `gt5.exe` è il gioco, compilato. Una piccola parte resta un interprete: il
  codice dei processori ausiliari che la traduzione non ha trovato in anticipo viene eseguito passo per passo. Il
  log del gioco conta ognuno di questi passi; nelle partite controllate qui il conteggio è rimasto a zero.

**Dove entra RPCS3** (l'emulatore PS3), solo in questi punti:

- All'installazione, lo strumento del port legge le chiavi di decrittazione di Sony da due file pubblici del codice
  di RPCS3 su GitHub, a una versione fissa controllata tramite SHA-256. Questo repository non contiene chiavi.
- Le patch della comunità di RPCS3 (`patch.yml`) possono diventare mod nella pagina **Mod** del launcher, se lo
  chiedi.
- RPCS3 è stato letto per capire come si comporta la PS3, ma il suo codice non viene copiato.
- I salvataggi di RPCS3 si possono copiare ([salvataggi](FAQ.md#saves)).

**Che cosa non è.**

- Non è il gioco. Serve un dump del tuo disco; il gioco viene compilato a partire da quello sul tuo PC, e ciò che
  viene compilato non va mai condiviso. Un download che contiene già il gioco (su Telegram, Bilibili, Baidu, Yandex
  o altrove) non viene da questo progetto.
- Non è completo. Quasi tutto il gioco funziona, ma su molti PC il processore tiene le gare sotto i 60 fotogrammi al
  secondo.
- Non è fatto da Sony né da Polyphony Digital, né insieme a loro.

<a id="what-you-need"></a>

## Che cosa serve

- **Windows 10 o 11 a 64 bit**, oppure un Linux a 64 bit.
- **Un dump del tuo disco di GT5**: Europa (BCES00569), Nord America (BCUS98114) o Asia (BCAS20108), come cartella
  con dentro `PS3_GAME` o come `.iso` decrittato. Basta la versione 1.00 del disco: gli aggiornamenti fino al 2.17 e
  il GT5 Master Mod si aggiungono dopo dal launcher ([cosa gira su quale copia](COMPATIBILITY.md#game-copies)).
- **Un processore a 64 bit con SSE4.2** (Intel dal 2008, AMD dal 2011).
- **Una scheda video con Direct3D 12** (o Vulkan).
- **Almeno 8 GB di memoria**; con 16 GB la prima compilazione è più veloce.
- **Circa 25 GB liberi** sul disco di installazione.
- **Una connessione a internet** per l'installazione: circa 1,5 GB di strumenti di compilazione e il codice del
  port.

<a id="how-long"></a>

## Quanto ci vuole

Circa un'ora la prima volta su un PC desktop recente; di più su un portatile o su un vecchio processore a 4 core.
Il programma di installazione calcola una stima per il tuo PC e la mostra a ogni passo. Gli aggiornamenti
ricompilano solo ciò che è cambiato: spesso pochi minuti.

<a id="install"></a>

## Installare in tre passi

1. Scarica **[GT5-Installer.bat](https://github.com/MormonFTP-hub/gt5-recomp/releases/latest/download/GT5-Installer.bat)**
   dalla [pagina delle versioni](https://github.com/MormonFTP-hub/gt5-recomp/releases) e fai doppio clic. Se
   Windows avvisa per un file scaricato, scegli **Ulteriori informazioni** e poi **Esegui comunque**.
2. Scegli il gioco (la cartella del dump con dentro `PS3_GAME`, o un `.iso`) e una cartella di installazione, leggi
   la riga delle licenze sopra **Install** e premi **Install**.
3. Alla fine, fai doppio clic su **Gran Turismo 5 (PC)** sul desktop e premi **Gioca**.

Questo repository e [RecompLauncher](https://recomplauncher.com/game/gt5-recomp) sono gli unici posti ufficiali.

<a id="will-it-run"></a>

## Girerà sul mio PC?

Quasi ogni PC Windows degli ultimi dieci anni con una scheda video DirectX 12 può compilare e avviare il gioco. Le
gare sono un'altra cosa: in gara comanda il **processore**, non la scheda video, e una griglia completa di 16 auto
è il caso più pesante. Quello che hanno riferito i giocatori:

- Con un vecchio processore a 6 core, una gara con 16 auto gira a **circa 30-35** fotogrammi al secondo con le
  impostazioni del gioco, e intorno a 55 con impostazioni più leggere. Con 8 avversari o meno resta a 60 quasi
  sempre.
- Con un processore recente a 8 core, o un 6 core veloce, le gare girano a 45-60 e calano alla partenza.
- Con un processore a 4 core o un portatile, oggi aspettati molto meno di 30 in gara.
- Lo **Steam Deck** gira a quasi 60 con le sue impostazioni; con quelle del gioco, a circa 33.

[`check-my-pc.ps1`](https://github.com/MormonFTP-hub/gt5-recomp/raw/main/check-my-pc.ps1) controlla il tuo PC prima
dell'installazione e dice in parole semplici (in inglese) cosa aspettarti: clic destro > **Esegui con PowerShell**.
Non installa né cambia nulla e non usa internet. Dettagli e tabella completa: [Will it run on my PC?](WILL-IT-RUN.md)

<a id="is-it-safe"></a>

## È sicuro?

Il programma di installazione è un file di testo che puoi leggere prima di avviarlo. Scarica il codice di questo
progetto e strumenti di compilazione open source dai posti di [questo elenco](SAFETY.md#downloads), controlla ogni
download con un checksum scritto negli script e compila il gioco a partire dal tuo disco. Tutto finisce in una
cartella che scegli tu. Non installa nulla in Windows e non chiede diritti di amministratore.

- Windows può mostrare **"PC protetto da Windows"** perché il file non è firmato: **Ulteriori informazioni** >
  **Esegui comunque**.
- Un antivirus può fermare la compilazione o il gioco, perché `gt5.exe` viene creato sul tuo PC e nessun altro PC
  ha quel file identico. Consenti la cartella di installazione (non tutto il disco) e premi **Try again**. Non
  spegnere l'antivirus.
- Le copie che contengono già il gioco non vengono da questo progetto, possono contenere qualsiasi cosa e non si
  possono aggiornare. Altro: [Is it safe?](SAFETY.md)

<a id="help"></a>

## Aiuto

- Prima: [domande e risposte](FAQ.md) e i [problemi noti](../STATUS.md#known-problems).
- Chiedere: il [Discord del Workshop](https://discord.gg/xvhGcuD7Kk) (#gt5-help).
- Segnalare un problema: il [modulo](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=2-problem.yml),
  con il `.zip` di launcher > **?** > **Salva rapporto** (il tuo nome utente e le tue cartelle
  vengono tolti dal file).
