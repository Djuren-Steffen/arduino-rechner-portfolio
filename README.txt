# Arduino Rechner – Portfolio Projekt

Dieses Repository enthält die vollständige Umsetzung eines einfachen Rechners auf Basis eines Arduino UNO R3, der über eine serielle Schnittstelle (UART über USB) mit einer PC-Anwendung kommuniziert.

Ziel des Projekts ist es, die serielle Kommunikation zwischen PC und Mikrocontroller praktisch umzusetzen sowie grundlegende Konzepte der modularen Softwareentwicklung, Fehlerbehandlung und Nachvollziehbarkeit zu demonstrieren.

---

## Projektübersicht

Das Gesamtsystem besteht aus zwei klar getrennten Software-Komponenten:

### 1. PC-Anwendung (C++)
**Pfad:** `pc_app/`

Die PC-Anwendung ist ein Konsolenprogramm, das:
- Rechenausdrücke vom Benutzer entgegennimmt (z. B. `34 * 72`)
- diese über die serielle Schnittstelle an den Arduino sendet
- die Antwort des Arduino empfängt und anzeigt
- alle relevanten Ereignisse in einer Logdatei protokolliert

### 2. Arduino-Programm
**Pfad:** `arduino/C_Projekt.ino`

Der Arduino:
- empfängt Rechenausdrücke als Text über die serielle Schnittstelle
- zerlegt diese in Operanden und Operator
- führt die Berechnung aus
- sendet das Ergebnis oder eine Fehlermeldung an den PC zurück

---

## Voraussetzungen

### Hardware
- Arduino UNO
- USB-Kabel

### Software
- Arduino IDE
- C++ Compiler (clang++)
- Terminal / Kommandozeile

---

## Arduino-Programm starten

1. Arduino UNO per USB mit dem PC verbinden
2. Arduino IDE öffnen
3. Datei `arduino/Djuren-Steffen_IU14100096_DLBROEPRS01_D_Arduino-Sketch.ino` öffnen
4. Board: **Arduino Uno** auswählen
5. Passenden seriellen Port auswählen
6. Sketch auf den Arduino hochladen

Nach dem Start meldet sich der Arduino über die serielle Schnittstelle mit:
Arduino bereit. Bitte Ausdruck senden (z.B. 34 * 72).

---

## PC-Anwendung kompilieren und starten

⚠️ Hinweis:  
Die PC-Anwendung wird **über das Terminal** gestartet, nicht direkt durch Öffnen der `main.cpp`.


1.Mit VSC(Visual Studio Code) den Ordner `pc_app` öffnen
2.Unter Terminal ein neues Terminal starten
3.Code kompilieren --> clang++ -std=c++17 main.cpp -o pc_app
4.Dann kann die Eingabe erfolgen

Während der Laufzeit werden alle relevanten Ereignisse zusätzlich in der Datei log.txt protokolliert.