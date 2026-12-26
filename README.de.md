# CDS Online Co-op

[![Discord: Server beitreten](https://img.shields.io/badge/Discord-Server%20beitreten-5865F2?logo=discord&logoColor=white)](https://discord.gg/nyTPv7aUPQ) für Fragen und Fehlermeldungen, falls Sie nicht auf GitHub schreiben möchten (auf Englisch).

**Die Kampagne von *Conflict: Desert Storm* (2002) online mit einem Freund spielen, jeder am eigenen PC oder Steam Deck.**

Diese Seite ist die Kurzfassung auf Deutsch. Sie wurde von einer KI übersetzt und noch von keinem Muttersprachler geprüft: Hinweise auf Fehler sind willkommen. Vollständig ist die englische Fassung: [README.md](README.md) und [INSTRUCTIONS.md](INSTRUCTIONS.md).

Das ist eine unfertige, inoffizielle Fan-Mod. Rechnen Sie mit Fehlern.

## Was Sie brauchen
- Ihr eigenes Conflict: Desert Storm, die **Steam- oder die GOG-Version**. Es sind keine Spieldateien enthalten.
- Für den Koop zwei Personen, die beide das Spiel besitzen und dieselbe Version der Mod haben.

Getestet wurde nur unter Windows 11 und auf einem Steam Deck. Im Online-Koop haben zwei Spieler bisher 5 von 15 Einsätzen zu Ende gespielt (1, 2, 3, 4 und 5A); die ganze Kampagne hat noch niemand durchgespielt. Der Stand jedes Einsatzes steht auf GitHub im [Fahrplan](ROADMAP.md) (auf Englisch). Die GOG-Version funktioniert bei einem Spieler, wir selbst haben sie nicht. **Andere Versionen des Spiels, zum Beispiel die deutsche CD von 2002, sind nicht getestet.** Erkennt das Setup Ihr Spiel nicht, sagt es das und ändert nichts. Für Deutsch brauchen Sie keine deutsche Version: Die Texte und die Stimmen in den Einsätzen stecken schon in der Steam-Version.

## Installieren
Die Sprachauswahl gibt es ab Version 0.26 beta, einer Vorabversion („Pre-release“) unter [Releases](../../releases). Die dort mit „Latest“ markierte Version 0.24 hat sie noch nicht.

**Windows**
1. Die ZIP-Datei herunterladen und entpacken.
2. Das Spiel schließen, `DesertStormModSetup.exe` starten und **Install** drücken. Die Steam-Version wird von selbst gefunden; bei GOG wählen Sie den Ordner des Spiels mit **Browse**. Windows warnt vielleicht, weil das Programm nicht signiert ist: **Weitere Informationen > Trotzdem ausführen**.
3. Das Spiel wie gewohnt starten.

**Steam Deck**
1. Den Einschaltknopf gedrückt halten, zum Desktop wechseln, dieselbe ZIP-Datei herunterladen und entpacken.
2. Im entpackten Ordner **Install on Steam Deck** doppelt anklicken.
3. Das Spiel wie gewohnt starten, im Gaming-Modus oder im Desktop-Modus.

## Sprache einstellen
Vor dem Spiel öffnet sich ein kleines Fenster. Dort auf **Settings** klicken und unten rechts bei **Game language** „Deutsch“ wählen. Danach sind das Spiel, die Seiten der Mod und die Stimmen in den Einsätzen deutsch. Englisch bleiben die Sprache in den Zwischensequenzen und die gesprochenen Ziele, weil die Steam-Version diese Tondateien nur auf Englisch hat. Im Koop kann jeder seine eigene Sprache nehmen.

## Zu zweit spielen
**Mit einer Steam-Einladung**
1. Einer wählt **MULTIPLAYER > ONLINE-KOOP > SPIEL HOSTEN**, dann den Einsatz, in der Zeile **EINLADEN** den Freund, und drückt Eingabe.
2. Der andere nimmt die Einladung im Steam-Chat an, am besten im Hauptmenü des Spiels.
3. Der Host drückt **SPIEL STARTEN**.

**Im Heimnetz (LAN) oder über eine IP-Adresse**
1. Einer hostet wie oben. Auf seinem Bildschirm steht eine Adresse.
2. Der andere wählt **SPIEL BEITRETEN**, gibt die Adresse ein (oder Strg+V) und drückt **VERBINDEN**.
3. Fragt Windows nach der Firewall, private Netzwerke erlauben. Über das Internet geht es am einfachsten mit einem VPN-Programm wie Radmin VPN, Tailscale oder ZeroTier; ohne VPN muss der Host den UDP-Port 41700 im Router an seinen PC weiterleiten.

Geben Sie Ihre Adresse nur Leuten, denen Sie vertrauen.

## Allein spielen
**EINZELSPIELER > EIGENE KAMPAGNEN > KAMPAGNE MIT FAHRZEUGEN** enthält alle 15 Einsätze mit den Fahrzeugen, den Panzern mit Maussteuerung und der Sandbox.

| Taste | Wirkung |
|---|---|
| F5 | Trainer: Fahrzeuge rufen, Cheats, Panzer, Einsätze |
| F6 | Freie Kamera; F5 öffnet dann die Sandbox |
| F7 | Ausrüstung des Trupps ändern |
| M | Minikarte zoomen |
| X (halten) | Im Zielfernrohr die Luft anhalten |
| F11 | Bildrate, im Koop auch der Ping |

Mit dem Controller: View (Share) halten und Steuerkreuz nach oben öffnet den Trainer.

## Gut zu wissen
- Im Online-Koop kann man **nicht speichern**. Der Host kann aber jeden Einsatz wählen.
- Es spielen zwei Leute online, nicht mehr. Wer aus dem Spiel fällt, kann in den laufenden Einsatz nicht zurück.
- Vor einer längeren Unterbrechung Esc (Start) drücken: In der Pause wartet das Spiel beliebig lange auf den anderen, auch wenn dessen Steam Deck schläft. Ohne Pause endet der Koop nach 10 Sekunden ohne Verbindung.
- Geteilter Bildschirm und Versus sind mit dieser Mod nicht getestet.

## Ein Problem melden
Bitte [ein Issue öffnen](../../issues), gern auf Deutsch: welcher Einsatz, was passiert ist, und dazu `DesertStormFix.log` aus dem Ordner des Spiels (im Koop von beiden PCs). Sehen Sie die Datei vorher durch, sie kann Steam-Namen und Netzwerkadressen enthalten. Klappt die Installation nicht, sagt das Setup warum und speichert `CDS-setup-log.txt` neben sich: Bitte diese Datei schicken.

## Virenwarnungen
Manche Virenscanner melden das Setup. Wir halten das für Fehlalarme: Das Programm ist neu, nicht signiert und ändert ein paar Bytes der Spieldatei. Einzelheiten stehen in der [englischen Fassung](README.md#antivirus-warnings). Schalten Sie Ihren Virenschutz dafür bitte nicht ab. Wenn Sie ein ungutes Gefühl haben, lassen Sie es einfach.

## Entfernen
Das Setup noch einmal starten und **Remove the mod** drücken, auf dem Steam Deck **Remove from Steam Deck**. Das Spiel ist dann wieder wie vorher, Ihre Spielstände bleiben.

## Wer es gemacht hat
Aufgebaut auf DesertStormFix und PivotalModKit von eSKylezZ. Alle Beteiligten und Lizenzen: [CREDITS.md](CREDITS.md). Conflict: Desert Storm gehört seinen Eigentümern; dieses Projekt steht in keiner Verbindung zu ihnen oder zu Valve.

**Mit KI gemacht:** Der eigene Code, die Tests und die Texte dieser Mod stammen von einer KI (Claude von Anthropic), geleitet und gespielt von einem Menschen.
