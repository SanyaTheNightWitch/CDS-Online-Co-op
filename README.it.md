# CDS Online Co-op

[![Discord: entra nel server](https://img.shields.io/badge/Discord-entra%20nel%20server-5865F2?logo=discord&logoColor=white)](https://discord.gg/nyTPv7aUPQ) per domande e segnalazioni di bug, se preferisci non scrivere su GitHub (in inglese).

**Gioca la campagna di *Conflict: Desert Storm* (2002) online con un amico, ognuno sul proprio PC o Steam Deck.**

Questa pagina è la versione breve in italiano. È stata tradotta da un'IA e nessun madrelingua l'ha ancora controllata: le correzioni sono benvenute. La versione completa è in inglese: [README.md](README.md) e [INSTRUCTIONS.md](INSTRUCTIONS.md).

È una mod amatoriale, non ufficiale e non finita. Aspettati dei bug.

## Che cosa ti serve
- La tua copia di Conflict: Desert Storm, **versione Steam o GOG**. Non è incluso nessun file del gioco.
- Per la cooperativa, due persone che possiedono entrambe il gioco e hanno la stessa versione della mod.

La mod è stata provata solo su Windows 11 e su uno Steam Deck. In cooperativa online due giocatori hanno finito finora 5 delle 15 missioni (1, 2, 3, 4 e 5A); nessuno ha ancora finito tutta la campagna. Lo stato di ogni missione è su GitHub, nella [tabella di marcia](ROADMAP.md) (in inglese). La versione GOG funziona per un giocatore, ma noi non l'abbiamo. **Le altre versioni del gioco non sono state provate.** Se il programma di installazione non riconosce la tua copia, lo dice e non cambia niente. Non serve una versione italiana: i testi e le voci delle missioni sono già nella versione Steam.

## Installare
La scelta della lingua c'è dalla versione 0.26 beta, una versione preliminare ("Pre-release") in [Releases](../../releases). La 0.24, con la scritta "Latest", non ce l'ha ancora.

**Windows**
1. Scarica il file ZIP ed estrailo.
2. Chiudi il gioco, avvia `DesertStormModSetup.exe` e premi **Install**. La versione Steam viene trovata da sola; per GOG scegli la cartella del gioco con **Browse**. Windows può avvisare che il programma non è firmato: **Ulteriori informazioni > Esegui comunque**.
3. Avvia il gioco come al solito.

**Steam Deck**
1. Tieni premuto il pulsante di accensione, passa al desktop, scarica lo stesso ZIP ed estrailo.
2. Fai doppio clic su **Install on Steam Deck** nella cartella.
3. Avvia il gioco come al solito, in modalità di gioco o in modalità desktop.

## Scegliere la lingua
Prima del gioco si apre una piccola finestra. Premi **Settings** e scegli "Italiano" in basso a destra, alla voce **Game language**. Il gioco, le pagine della mod e le voci delle missioni sono allora in italiano. I dialoghi dei filmati e gli obiettivi parlati restano in inglese, perché la versione Steam ha quei suoni solo in inglese. In cooperativa ognuno può usare la propria lingua.

## Giocare in due
**Con un invito di Steam**
1. Uno sceglie **MULTIGIOCATORE > COOPERATIVA ONLINE > OSPITA UNA PARTITA**, poi la missione, poi l'amico alla riga **INVITA**, e preme Invio.
2. L'altro accetta l'invito nella chat di Steam, meglio se dal menu principale del gioco.
3. L'host sceglie **AVVIA LA PARTITA**.

**Nella rete di casa (LAN) o con un indirizzo IP**
1. Uno ospita come sopra. Sul suo schermo compare un indirizzo.
2. L'altro sceglie **UNISCITI A UNA PARTITA**, scrive quell'indirizzo (o Ctrl+V) e sceglie **CONNETTI**.
3. Se Windows chiede del firewall, consenti le reti private. Via Internet la cosa più semplice è un programma VPN come Radmin VPN, Tailscale o ZeroTier; senza VPN l'host deve inoltrare la porta UDP 41700 del router al proprio PC.

Dai il tuo indirizzo solo a persone di cui ti fidi.

## Giocare da solo
**GIOCATORE SINGOLO > CAMPAGNE PERSONALIZZATE > CAMPAGNA CON VEICOLI** ha tutte le 15 missioni con i veicoli, i carri che si puntano con il mouse e la sandbox.

| Tasto | Che cosa fa |
|---|---|
| F5 | Trainer: chiamare veicoli, trucchi, carro, missioni |
| F6 | Telecamera libera; con questa F5 apre la sandbox |
| F7 | Cambiare l'equipaggiamento della squadra |
| M | Zoom della minimappa |
| X (tieni premuto) | Trattenere il respiro nel mirino |
| F11 | Fotogrammi al secondo, e il ping in cooperativa |

Con il controller: tieni premuto View (Share) e premi la croce verso l'alto per aprire il trainer.

## Da sapere
- In cooperativa online **non si può salvare**. L'host può però scegliere qualsiasi missione.
- Due giocatori online, non di più. Chi si disconnette non può rientrare nella missione in corso.
- Prima di una lunga interruzione premi Esc (Start): in pausa il gioco aspetta l'altro giocatore quanto serve, anche se il suo Steam Deck è in standby. Senza pausa, la cooperativa finisce dopo 10 secondi senza connessione.
- Lo schermo diviso e la modalità versus non sono stati provati con questa mod.

## Segnalare un problema
[Apri una "issue"](../../issues), anche in italiano: la missione, che cosa è successo e il file `DesertStormFix.log` nella cartella del gioco (in cooperativa, quello di entrambi i PC). Controllalo prima di pubblicarlo: può contenere nomi di Steam e indirizzi di rete. Se l'installazione non riesce, il programma dice perché e salva `CDS-setup-log.txt` accanto a sé: invia quel file.

## Avvisi dell'antivirus
Alcuni antivirus segnalano il programma di installazione. Crediamo che siano falsi allarmi: è nuovo, non è firmato e cambia qualche byte del gioco. I dettagli sono nella [versione inglese](README.md#antivirus-warnings). Non disattivare l'antivirus per questo. Se non ti senti sicuro, non installarla: va benissimo così.

## Rimuovere la mod
Avvia di nuovo il programma di installazione e premi **Remove the mod**; su Steam Deck, **Remove from Steam Deck**. Il gioco torna com'era e i tuoi salvataggi restano.

## Crediti
Basata su DesertStormFix e PivotalModKit di eSKylezZ. Tutti gli autori e le licenze: [CREDITS.md](CREDITS.md). Conflict: Desert Storm appartiene ai suoi proprietari; questo progetto non è legato a loro né a Valve.

**Fatta con l'IA:** il codice proprio di questa mod, i test e i testi sono stati scritti da un'IA (Claude, di Anthropic), guidata da una persona che ha anche provato il gioco.
