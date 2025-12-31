/*
  Aufgabe 2 – Mikrocontroller: Einfacher Rechner (Arduino UNO)

  Ziel:
  - Der Arduino empfängt über die serielle Schnittstelle (UART über USB)
    einen mathematischen Ausdruck als Text, z.B. "34 * 72".
  - Der Text wird in Zahl1, Operator und Zahl2 zerlegt.
  - Der Arduino berechnet das Ergebnis (unterstützt +, -, *, /).
  - Das Ergebnis wird als Text an den PC zurückgesendet.

  Hinweis:
  Die Umsetzung ist bewusst einfach und gut nachvollziehbar gehalten,
  um die grundlegenden Konzepte der seriellen Kommunikation,
  String-Verarbeitung und Fehlerbehandlung zu demonstrieren.
*/

void setup()
{
  // Serielle Schnittstelle initialisieren (UART über USB)
  // Die Baudrate 9600 muss mit der PC-Anwendung übereinstimmen
  Serial.begin(9600);

  // Kurze Wartezeit, damit der serielle Monitor / das PC-Programm
  // ausreichend Zeit hat, sich mit dem Arduino zu verbinden
  delay(1000);

  // Startmeldung an den PC senden
  Serial.println("Arduino bereit. Bitte Ausdruck senden (z.B. 34 * 72).");
}

void loop()
{
  // Prüfen, ob Daten im seriellen Empfangspuffer vorhanden sind
  if (Serial.available() > 0)
  {
    // Eine komplette Zeile bis zum Newline-Zeichen einlesen
    // Der Serial Monitor und die PC-App senden typischerweise '\n'
    String eingabe = Serial.readStringUntil('\n');

    // Eingabe bereinigen:
    // - Entfernt führende und nachfolgende Leerzeichen
    // - Entfernt evtl. enthaltene '\r'-Zeichen
    eingabe.trim();

    // Falls nach dem Trimmen keine Daten übrig sind → nichts tun
    if (eingabe.length() == 0)
    {
      return;
    }

    // =========================
    // Schritt 1: Operator finden
    // =========================
    // Es werden die Positionen der erlaubten Operatoren gesucht
    int posPlus  = eingabe.indexOf('+');
    int posMinus = eingabe.indexOf('-');
    int posMal   = eingabe.indexOf('*');
    int posDiv   = eingabe.indexOf('/');

    // Position des gefundenen Operators und dessen Zeichen
    int  posOp = -1;
    char op    = '?';

    if (posPlus >= 0)       { posOp = posPlus;  op = '+'; }
    else if (posMinus >= 0) { posOp = posMinus; op = '-'; }
    else if (posMal >= 0)   { posOp = posMal;   op = '*'; }
    else if (posDiv >= 0)   { posOp = posDiv;   op = '/'; }

    // Wenn kein gültiger Operator gefunden wurde → Fehlermeldung
    if (posOp < 0)
    {
      Serial.println("FEHLER: Kein Operator gefunden. Erlaubt: + - * /");
      return;
    }

    // ==========================================
    // Schritt 2: Linken und rechten Teil abtrennen
    // ==========================================
    String teilLinks  = eingabe.substring(0, posOp);
    String teilRechts = eingabe.substring(posOp + 1);

    // Eventuelle Leerzeichen um die Zahlen entfernen
    teilLinks.trim();
    teilRechts.trim();

    // =====================================
    // Schritt 3: Eingaben auf Zahlen prüfen
    // =====================================
    // Prüfen ob es sich um eine ganze Zahl handelt
    // da String.toInt() bei ungültigen Eingaben sonst 0 liefern würde
    bool linksOk  = istGanzeZahl(teilLinks);
    bool rechtsOk = istGanzeZahl(teilRechts);

    if (!linksOk || !rechtsOk)
    {
      Serial.println("FEHLER: Bitte zwei ganze Zahlen senden, z.B. 34 * 72");
      return;
    }

    // Umwandlung der Strings in Zahlen
    long a = teilLinks.toInt();
    long b = teilRechts.toInt();

    // =====================
    // Schritt 4: Berechnung
    // =====================
    bool  ok           = true;
    long  ergebnisGanz = 0;
    float ergebnisFloat = 0.0;

    if (op == '+')
    {
      ergebnisGanz = a + b;
    }
    else if (op == '-')
    {
      ergebnisGanz = a - b;
    }
    else if (op == '*')
    {
      ergebnisGanz = a * b;
    }
    else if (op == '/')
    {
      // Division durch 0 explizit abfangen
      if (b == 0)
      {
        ok = false;
        Serial.println("FEHLER: Division durch 0 ist nicht erlaubt.");
      }
      else
      {
        // Für Division verwenden wir float,
        // damit auch Ergebnisse wie 5 / 2 = 2.5 möglich sind
        ergebnisFloat = (float)a / (float)b;
      }
    }

    // ==========================
    // Schritt 5: Ergebnis senden
    // ==========================
    if (ok)
    {
      Serial.print("OK: ");
      Serial.print(a);
      Serial.print(" ");
      Serial.print(op);
      Serial.print(" ");
      Serial.print(b);
      Serial.print(" = ");

      if (op == '/')
      {
        // Ausgabe mit 4 Nachkommastellen
        Serial.println(ergebnisFloat, 4);
      }
      else
      {
        Serial.println(ergebnisGanz);
      }
    }
  }
}

/*
  Hilfsfunktion:
  Prüft, ob ein String eine gültige ganze Zahl ist
  (optional mit Vorzeichen + oder -).

  Diese Prüfung ist zuverlässiger als nur toInt(),
  da toInt() bei ungültigen Eingaben ebenfalls 0 liefern würde.
*/
bool istGanzeZahl(String s)
{
  if (s.length() == 0) return false;

  int start = 0;

  // Optionales Vorzeichen am Anfang erlauben
  if (s[0] == '+' || s[0] == '-')
  {
    if (s.length() == 1) return false; // Nur "+" oder "-" ist keine Zahl
    start = 1;
  }

  // Alle restlichen Zeichen müssen Ziffern sein
  for (int i = start; i < s.length(); i++)
  {
    if (s[i] < '0' || s[i] > '9')
    {
      return false;
    }
  }

  return true;
}