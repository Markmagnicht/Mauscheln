# Hausregeln: Mauscheln – 15 Owe

Diese Spezifikation ist die bisher vorgeschlagene, noch nicht von der Familie bestätigte regionale Variante.

- Vier bis sechs Spieler, 52 Karten (keine Joker), 4 Handkarten, Rang 2–Ass.
- Jeder startet bei 15 Punkten. Der Geber rotiert pro Austeilung im Uhrzeigersinn.
- Je Spieler zwei Karten, offene Trumpfkarte, nochmals zwei Karten. Talon = übrige Karten; die offene Trumpfkarte bleibt außen vor.
- Beginn links vom Geber: mauscheln oder weitergeben. Der erste Mauschler verpflichtet sich zu mindestens zwei Stichen. Alle anderen (auch diejenigen, die weitergegeben haben) entscheiden der Reihe nach, ob sie mitgehen oder aussteigen.
- Niemand mauschelt: keine Punkteänderung, nächste Austeilung. Wenn niemand mitgeht, bekommt der Mauschler vier Punkte abgezogen. Alle anderen erhalten je einen Strafpunkt.
- Teilnehmende tauschen reihum ab dem Mauschler einmal 0–4 Handkarten gegen neue Karten des Talons. Abgelegte Karten werden nicht zurückgelegt. Ausgestiegene Karten bleiben verdeckt und werden nicht erneut gezogen.
- Der Mauschler spielt aus; danach der Gewinner des letzten Stichs. Es gibt vier Stiche.
- Farbzwang: ausgespielte Farbe bedienen. Trumpfzwang: Wenn die ausgespielte Farbe nicht vorhanden ist, muss Trumpf gespielt werden, sofern vorhanden. Andernfalls beliebige Karte. Stichzwang: Unter den erlaubten Karten muss, sofern möglich, die aktuell stärkste Karte überstochen werden.
- Trumpf schlägt sämtliche anderen Farben. Innerhalb der Trumpf- bzw. ausgespielten Farbe gewinnt die höchste Karte.

| Situation | Punktedifferenz |
|---|---:|
| Mitgeher, mindestens ein Stich | -1 je Stich |
| Mitgeher, kein Stich | +4 |
| Ausgestiegen | +1 |
| Mauschler, zwei bis vier Stiche | -1 je Stich |
| Mauschler, ein Stich | +4 |
| Mauschler, kein Stich | +8 |
| Niemand geht mit | -4 für Mauschler |

Punkte werden erst nach der ganzen Runde aktualisiert. Strafpunkte ersetzen den Stichabzug. Sobald mindestens ein Wert <= 0 ist, gewinnt der niedrigste Wert (Gleichstand: geteilter Sieg). Zusätzlich gibt es das optionale Rundenlimit; am Limit entscheidet ebenfalls der niedrigste Wert, auch wenn dieser positiv ist. Die Rundenbegrenzung ist eine ergänzte technische Hausregel zur Vermeidung sehr langer Partien und kann deaktiviert werden.

Noch nicht implementierte Sonderregeln: Herzrunde, Mitgeh-/Tauschverbot bei niedrigem Punktestand, Belli, Durchmarsch-Bonus, Doppelrunde. Diese Regeln sind nicht abschließend bestätigt.
