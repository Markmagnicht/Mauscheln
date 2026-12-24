# 15 Owe – Mauscheln

Ein österreichisches Stichkartenspiel für 4–6 Personen. Die Spielengine, Bots, Lobby und der HTTP-Server sind in C17 geschrieben. Die responsive Browseroberfläche verwendet HTML, CSS und JavaScript; sie benötigt keine JavaScript-Pakete und keine Internetverbindung zum Spielen.

## Start unter WSL / Linux

1. ZIP entpacken und den entpackten Ordner `mauscheln` in VS Code (WSL) öffnen.
2. Falls nötig: `sudo apt update && sudo apt install build-essential python3`.
3. Im WSL-Terminal im Projektordner:

```sh
make run
```

4. Im Windows-Browser `http://localhost:8080` öffnen. Das Terminal offen lassen. Mit `Ctrl+C` wird der Server beendet.

Alternativ: `bash start.sh`. Bei einem belegten Port: `make && ./build/mauscheln --port 8090`, dann `http://localhost:8090` öffnen.

## Spielmodi

- **Gegen Bots:** Ein Mensch, 3–5 Bots.
- **Am Gerät:** 2–6 menschliche Spieler, verbleibende Plätze sind Bots. Das Gerät wird weitergegeben; die Anzeige verdeckt vor dem Wechsel die Hand. Ein lokales Gerät ist eine gemeinsame Vertrauenszone, keine Sicherheitsgrenze gegen jemanden, der Browser-Entwicklertools nutzt.
- **Online:** Gastgeber erstellt eine Lobby mit 4–6 Plätzen. Gäste öffnen die Adresse desselben Servers, wählen „Beitreten“ und geben den sechsstelligen Lobby-Code ein. Beim Start werden freie Plätze zu Bots. Jeder Online-Gast sieht nur seine eigenen Karten. Nach 60 Sekunden Inaktivität kann der Host einen Gast durch einen Bot ersetzen. Ein Reload im selben Tab nimmt die Sitzung wieder auf, solange der Server läuft.

Der Server ist autoritativ: Er mischt, verwaltet Hände und Punkte, und lehnt ungültige oder fremde Aktionen ab. Der Browser fragt den Zustand ungefähr jede Sekunde ab; Bots spielen serverseitig. Spielstände sind im Arbeitsspeicher. Wenn der Server beendet oder neu gestartet wird, gehen die Lobbys verloren. Ungenutzte Lobbys können nach zwei Stunden neu vergeben werden. Ein Server unterstützt bis zu 32 Lobbys gleichzeitig, aber ist für kleine private Gruppen ausgelegt.

### Mit Freunden im selben Netzwerk

Auf einem Linux-Rechner:

```sh
make
./build/mauscheln --bind 0.0.0.0 --port 8080
```

Freunde öffnen `http://<LAN-IP-des-Hosts>:8080` und geben den Lobby-Code ein. Firewall und Netzwerk müssen den Port erlauben. Bei WSL2 ist der Gast üblicherweise in einem virtuellen Netzwerk; Zugriff von anderen Geräten kann je nach Windows-/WSL-Netzwerkmodus zusätzliche Konfiguration benötigen. Die Windows-Adresse muss von den anderen Geräten erreichbar und der Port auf die WSL-Instanz weitergeleitet sein. Verwende nur ein vertrauenswürdiges Netzwerk. Die Kommunikation ohne HTTPS ist unverschlüsselt.

### Über das Internet

Du brauchst keinen eigenen gemieteten Server für Solo- und Hotseat-Spiele. Für internetweiten Mehrspieler muss jedoch ein erreichbarer Rechner das C-Programm ausführen. Für kleine private Runden ist ein gemeinsames privates VPN eine Möglichkeit. Für einen dauerhaft erreichbaren Link kannst du einen Linux-VPS oder Container-Host verwenden; die Spieloberfläche und die API kommen aus demselben Prozess.

Der mitgelieferte Dockerfile ist ein Beispiel:

```sh
docker build -t mauscheln .
docker run --rm -p 127.0.0.1:8080:8080 mauscheln
```

Für externe Nutzung, stelle einen HTTPS-Reverse-Proxy und angemessenen Zugriffsschutz vor den Container. Dieser einfache HTTP-Server besitzt keine TLS-Verschlüsselung, kein Benutzerkonto-System, keine Ratenbegrenzung und keine Persistenz. Er sollte **nicht unverändert direkt öffentlich ins Internet gestellt** werden. Prüfe vor öffentlichem Betrieb Last, Sicherheit und Zugangsschutz; es wurde keine externe Hosting-Infrastruktur eingerichtet.

## Regeln & Bots

Siehe [RULES.md](RULES.md). Die Hausregeln waren noch nicht endgültig bestätigt. Der Standard ist 50 Runden als optionales Limit (20, 50, 100 oder unbegrenzt in der Oberfläche), denn Strafpunkte können zu sehr langen Partien führen. Bei einem Limit gewinnt der niedrigste Punktestand. Andernfalls gilt das Ziel 0 oder weniger.

- Easy: einfache zufällige Entscheidungen aus erlaubten Aktionen.
- Medium: Bewertungsheuristik, Trumpfpriorisierung, taktischer Kartenwechsel.
- Hard: zusätzlich Kenntnis öffentlich gespielter Karten, Abschätzen höherer noch unbekannter Karten und Berücksichtigung des eigenen Punktestands.
- Expert: Monte-Carlo-Auswertung hypothetischer verdeckter Hände für Gebote, Kartenwechsel und Spielzüge. Simuliert mit einer einfachen Stichheuristik; keine perfekte bzw. garantiert optimale KI. Die Simulation nutzt keine tatsächlichen gegnerischen Karten oder die unbekannte Deckreihenfolge. Sie schätzt unbekannte Karten zufällig und leitet noch nicht jede mögliche Karteninformation aus dem bisherigen Spiel ab.

## Projektstruktur

```text
include/game.h      Datenmodell, Game Engine, Bot-View
src/game.c          Deck, Phasen, Stichzwang, Punkte
src/bot.c           Vier Bot-Stufen, Monte Carlo
src/server.c        POSIX HTTP-Server, Lobbys, Sitzungen
web/index.html      Browseroberfläche
web/style.css       Responsives Layout
web/app.js          UI, Netzwerk, lokale Geräteübergabe
tests/test_game.c   Regeltests und Bot-Partien
tests/test_http.py  API-Integrationstests
Makefile            Build und Tests
```

`game.c` und `bot.c` sind unabhängig von der Oberfläche. Die Bot-View enthält nur die eigene Hand und öffentliche Informationen. Zur Laufzeit werden keine externen Bibliotheken benötigt.

## Tests

```sh
make test     # C-Regeltests, 192 vollständige Bot-Spiele und HTTP-Integration
make debug    # AddressSanitizer + UndefinedBehaviorSanitizer
make clean
```

In der Entwicklungsumgebung liefen die automatisierten Game-Engine- und HTTP-Tests erfolgreich. Die Browser-JavaScript-Syntax wurde zusätzlich mit `node --check web/app.js` geprüft. AddressSanitizer und UndefinedBehaviorSanitizer liefen ebenfalls erfolgreich für die C- und HTTP-Tests (LeakSanitizer musste wegen einer Einschränkung der Testumgebung deaktiviert werden). Der Docker-Build wurde in dieser Umgebung nicht ausgeführt. Ein automatisierter echter Browser-UI-Test konnte nicht abgeschlossen werden, da die Chromium-Binärdatei in der Testumgebung fehlte. Das Design und die Darstellung auf realen Geräten müssen daher noch praktisch überprüft werden.
