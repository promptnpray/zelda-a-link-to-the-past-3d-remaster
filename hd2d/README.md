# Zelda 3 HD-2D

*A Link to the Past* mit echter 3D-Welt und Pixelfiguren.

Kurzanleitung auf Deutsch. The full English guide is the README.md of the project.

Das ist eine inoffizielle Fan-Mod auf Basis von [snesrev/zelda3](https://github.com/snesrev/zelda3). Sie enthält **keine Spieldaten**. Du brauchst dein eigenes Spiel: *Zelda – A Link to the Past (USA)* als `.sfc` oder `.smc`.

1. Das Spiel starten: auf dem Mac *Zelda 3 HD-2D*, unter Windows `zelda3.exe`, unter Linux `./zelda3` im Terminal. Beim ersten Mal warnt das System. Mac: Systemeinstellungen → Datenschutz & Sicherheit → Dennoch öffnen. Windows: Weitere Informationen → Trotzdem ausführen.
2. Beim ersten Start die eigene Spieldatei auf das Fenster ziehen. Der Rest passiert von allein und nur einmal. Es wird nichts hochgeladen.
3. **Esc** (oder den linken Stick drücken) öffnet die Einstellungen: 3D, Bildfilter, Effekte (jeder Teil einzeln), Vollbild oder randlos (Windows, Linux), Tageszeit, Kamera, Lautstärke, Klang, Tasten, Sprache.

| Taste | |
| --- | --- |
| Pfeile | gehen |
| X / Y | A (heben, laufen) / B (Schwert) |
| S / A | X (Landkarte) / Y (Item) |
| C / V | voriges / nächstes Item |
| Enter / rechte Umschalttaste | Items / Karte und Speichern |
| Umschalt+F1…F10, F1…F10 | Spielstand sichern, laden |
| H, M, E, F | 3D, Leuchten und Tiefe, Effekte, Bildrate |

**Bildfilter:** unter **Esc → Bildfilter** gibt es Glättung (2xSaI, Super Eagle, HQ2X bis HQ4X …), eine Röhre (CRT) mit gewölbtem Glas und Punktmuster, TV-Signal, Scanlines und Graustufen, in 3D und 2D. Bei der Röhre lassen sich Wölbung, Format (ganzes Bild oder 4:3) und Punktmuster (kräftig oder fein) wählen. Wie im Kinderzimmer: stark gewölbt, 4:3, TV-Signal „Composite“.

**Stil der 3D-Ansicht:** ebenfalls unter **Esc → Bildfilter**. *Spielzeugwelt* ist glatt und geformt wie ein kleines Modell, bei *Feine Pixel* bekommt jeder Pixel Licht. Am Anfang aus.

**Deutsche Texte:** Das Spiel selbst läuft immer mit der USA-Fassung. Wer es auch auf Deutsch (oder Französisch) hat, zieht diese Datei beim ersten Start oder später ins laufende Spiel. Die Texte sind sofort da, die Spielstände bleiben. Umschalten: **Esc → Sprache des Spiels**. Nur was als Bild gezeichnet ist, etwa auf dem Item-Bildschirm, bleibt englisch.

**Eigene Musik:** MSU-1-Dateien als `msu/alttp_msu-1.pcm`, `-2.pcm` … in den Ordner legen, sie werden von allein gefunden. Fehlt ein Stück, spielt das Original. In den Einstellungen lässt sich das umschalten.

**Eigene Dateien:** Spielstände (`saves`), Musik (`msu`) und `zelda3.ini` liegen neben dem Spiel, auf dem Mac unter `~/Library/Application Support/Zelda 3 HD-2D`. Mit RecompLauncher liegen sie in `recompdata` im Ordner des Spiels: Um alte Spielstände mitzunehmen, den Ordner `saves` einmal dorthin kopieren.

**Langsamer Rechner:** unter **Esc → Bildfilter** die 3D-Auflösung auf 75 % oder 50 % stellen, Röhre, TV-Signal sowie „Leuchten und Tiefe“ aus lassen. Nötig ist OpenGL 3.3.
