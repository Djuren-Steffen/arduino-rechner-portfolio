// main.cpp (macOS) - PC-App für Arduino-Rechner über UART/USB
// Aufgabe: PC nimmt Rechenausdruck entgegen, sendet ihn als Textzeile an Arduino,
//         liest Ergebnis/Fehlerzeile zurück und protokolliert alles in log.txt.
//
// Build: clang++ -std=c++17 main.cpp -o pc_app
// Run:   ./pc_app
//
// ------------------ Alternativen (Kurzüberblick) ------------------
// A) Serielle Kommunikation
//    - Statt termios/posix: Bibliothek wie "libserialport" (einfacher, aber weniger transparent)
//    - Statt eigenem Timeout-Read: blocking read (einfacher, aber Programm kann hängen)
//
// B) Protokoll / Datenformat
//    - Textbasiert (hier): gut zum Debuggen, leicht verständlich
//    - Binärprotokoll: effizienter, aber aufwändiger zu testen/fehleranfälliger
//
// C) Logging
//    - Sofort schreiben (unitbuf/flush): gut für Debugging (hier genutzt)
//    - Gepuffert schreiben: schneller, aber bei Absturz fehlen evtl. letzte Einträge
// ---------------------------------------------------------------

#include <iostream>
#include <fstream>
#include <string>
#include <chrono>
#include <ctime>
#include <cstring>

// POSIX/macOS: Systemfunktionen für serielle Ports
#include <fcntl.h>        // open(), fcntl()
#include <unistd.h>       // read(), write(), close()
#include <termios.h>      // Port-Konfiguration (Baudrate, 8N1, Raw-Mode)
#include <sys/select.h>   // select() für Timeout beim Lesen
#include <sys/time.h>     // timeval

static const bool DEBUG = false;          // true = zusätzliche Debug-Ausgaben im Terminal
static const bool LOG_READY_LINE = false; // true = Startup-Zeile "Arduino bereit..." auch loggen

// ===== Zeitstempel =====
// Zweck: Log-Datei soll nachvollziehbar sein (wann wurde was gesendet/empfangen).
// Hinweis: Format ist frei wählbar 
std::string zeitstempel() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);

    char buf[64];
    std::strftime(buf, sizeof(buf), "%a %b %d %H:%M:%S %Y", std::localtime(&t));
    return std::string(buf);
}

// ===== Serial Port öffnen + konfigurieren =====
// Rückgabe: fd >= 0 bei Erfolg, -1 bei Fehler.
//
// Typische Fehlerursachen (aus Projekt):
// 1) Portname falsch (Device-Datei stimmt nicht)
// 2) Port blockiert (z.B. Arduino IDE Serial Monitor offen)
// 3) Kabel / Arduino nicht verbunden
int openSerial(const std::string& device, int baud = B9600) {
    // O_RDWR   : lesen+schreiben
    // O_NOCTTY : nicht "controlling terminal" werden
    // O_NONBLOCK: nicht-blockierend öffnen 
    int fd = open(device.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) return -1;

    termios tty{};
    // aktuelle Port-Einstellungen lesen
    if (tcgetattr(fd, &tty) != 0) {
        close(fd);
        return -1;
    }

    // Baudrate setzen (muss zur Arduino-Serial.begin(...) passen)
    cfsetispeed(&tty, baud);
    cfsetospeed(&tty, baud);

    // 8N1 konfigurieren: 8 Datenbits, keine Parität, 1 Stopbit
    tty.c_cflag = (tty.c_cflag & ~CSIZE) | CS8;   // 8 bit
    tty.c_cflag |= (CLOCAL | CREAD);              // Empfänger aktivieren
    tty.c_cflag &= ~(PARENB | PARODD);            // keine Parität
    tty.c_cflag &= ~CSTOPB;                       // 1 Stopbit
    tty.c_cflag &= ~CRTSCTS;                      // kein Hardware-Flow-Control

    // Input: keine Software-Flusskontrolle, keine Zeichen-Konvertierung
    tty.c_iflag &= ~(IXON | IXOFF | IXANY);
    tty.c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL);

    // Raw-Mode: keine kanonische Verarbeitung (Byte/Zeichen selbst auswerten)
    tty.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);
    tty.c_oflag &= ~OPOST;

    // VMIN/VTIME = 0: Blockierung/Timeout steuern über select()
    tty.c_cc[VMIN]  = 0;
    tty.c_cc[VTIME] = 0;

    // Puffer leeren 
    tcflush(fd, TCIOFLUSH);

    // Einstellungen übernehmen
    if (tcsetattr(fd, TCSANOW, &tty) != 0) {
        close(fd);
        return -1;
    }

    // zurück auf blocking mode:
    // - hier: select() vor dem read(), damit wir trotzdem Timeouts haben
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags & ~O_NONBLOCK);

    return fd;
}

// ===== Eine Zeile lesen (bis '\n') mit Timeout =====
// Rückgabe: true wenn eine (nicht-leere) Zeile empfangen wurde,
//          false bei Timeout oder Fehler.
//
// Warum Timeout?
// - schützt vor "Hängen", wenn Arduino nicht antwortet / Reset / Kabelproblem / Portstörung
//
// Umsetzung:
// - select() wartet max. timeoutMs auf lesbare Daten
// - read() liest Zeichen für Zeichen bis '\n'
bool readLineTimeout(int fd, std::string& outLine, int timeoutMs) {
    outLine.clear();
    char ch;

    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);

    while (true) {
        auto now = std::chrono::steady_clock::now();
        if (now >= deadline) return false;

        auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now);
        int ms = (int)remaining.count();

        fd_set set;
        FD_ZERO(&set);
        FD_SET(fd, &set);

        timeval tv{};
        tv.tv_sec  = ms / 1000;
        tv.tv_usec = (ms % 1000) * 1000;

        // select(): wartet bis Daten da sind oder Timeout
        int rv = select(fd + 1, &set, nullptr, nullptr, &tv);
        if (rv <= 0) return false; // 0 = Timeout, <0 = Fehler

        // Daten sind da -> 1 Zeichen lesen
        int n = (int)read(fd, &ch, 1);
        if (n <= 0) return false;

        // CR '\r' ignorieren 
        if (ch == '\r') continue;

        // LF '\n' beendet eine Zeile
        if (ch == '\n') break;

        outLine.push_back(ch);

        // Sicherheitslimit: falls keine Newline kommt --> Abbruch
        if (outLine.size() > 512) break;
    }

    // "Trimmen": Leerzeichen/Tabs am Anfang und Ende entfernen.
    // Zweck: robuste Verarbeitung, falls Arduino z.B. " OK: 2 + 2 = 4 " sendet.
    while (!outLine.empty() && (outLine.back() == ' ' || outLine.back() == '\t')) outLine.pop_back();
    size_t start = 0;
    while (start < outLine.size() && (outLine[start] == ' ' || outLine[start] == '\t')) start++;
    if (start > 0) outLine = outLine.substr(start);

    return !outLine.empty();
}

// ===== Senden (inkl. newline) =====
// Das Protokoll ist zeilenbasiert: jede Anfrage endet mit '\n'.
// So kann der Arduino einfach bis newline lesen (readStringUntil / eigenes Parsen).
bool writeLine(int fd, const std::string& line) {
    std::string msg = line;

    // Falls der Anwender keine newline eingegeben hat, wird sie hinzugefügt
    if (msg.empty() || msg.back() != '\n') msg.push_back('\n');

    // write() schreibt in den seriellen Port (USB-UART)
    ssize_t n = write(fd, msg.c_str(), msg.size());
    return n == (ssize_t)msg.size();
}

// Startup-Text des Arduino erkennen.
// Hintergrund: Beim Öffnen des Ports kann der Arduino resetten und "Arduino bereit..." senden.
// Diese Zeile ist KEIN Rechenergebnis -> wird übersprungen.
static bool isReadyLine(const std::string& s) {
    return s.rfind("Arduino bereit", 0) == 0; // String beginnt mit "Arduino bereit"
}

int main() {
    // ===== Einstellungen =====
    // Achtung: Portpfad ist systemabhängig.
    const std::string port = "/dev/cu.usbmodem14201";
    const int baud = B9600;

    // ===== Logdatei öffnen =====
    std::ofstream log("log.txt", std::ios::app);
    if (!log.is_open()) {
        std::cerr << "FEHLER: log.txt konnte nicht geöffnet werden.\n";
        return 1;
    }

    // Problem/Lernpunkt aus dem Projekt:
    // Ohne Flush/Unitbuf sieht man Logeinträge ggf. erst am Programmende (Pufferung).
    // Bei Debugging oder Absturz fehlen dann Informationen.
    // -> Lösung: unitbuf erzwingt sofortiges Schreiben nach jedem <<.
    log.setf(std::ios::unitbuf);

    log << "-----\n";
    log << zeitstempel() << " - PC-Programm gestartet\n";
    std::cout << "PC-Anwendung gestartet\n";

    // ===== Serial öffnen =====
    int fd = openSerial(port, baud);
    if (fd < 0) {
        // Zweites Problem aus dem Projekt:
        // "Port blockiert": häufig passiert das, wenn der Serial Monitor der Arduino-IDE noch offen ist.
        // Dann kann open() / Zugriff scheitern oder keine Daten kommen.
        std::cerr << "FEHLER: Konnte Port nicht öffnen: " << port << "\n";
        log << zeitstempel() << " - FEHLER: Port nicht geöffnet: " << port << "\n";
        log << zeitstempel() << " - Hinweis: Port evtl. blockiert (Serial Monitor/andere App) oder falscher Portpfad.\n";
        return 1;
    }

    // ===== Arduino-Startup: Ready-Zeile aufnehmen =====
    std::cout << "Info: Warte kurz auf Arduino-Start...\n";

    std::string line;
    bool gotStartup = readLineTimeout(fd, line, 2000);

    if (gotStartup) {
        if (DEBUG) std::cout << "[Debug] Startup-Zeile: " << line << "\n";

        if (isReadyLine(line)) {
            // Optional loggen, aber NICHT als Ergebnis behandeln
            if (LOG_READY_LINE) {
                log << zeitstempel() << " - Arduino -> PC: " << line << "\n";
            }
        } else {
            // falls Arduino direkt etwas anderes sendet --> trotzdem loggen
            log << zeitstempel() << " - Arduino -> PC: " << line << "\n";
        }
    } else {
        if (DEBUG) std::cout << "[Debug] Keine Startup-Zeile empfangen (ok)\n";
    }

    // ===== Hauptschleife =====
    // Interaktion: Benutzer -> PC -> Arduino -> PC -> Ausgabe + Log
    while (true) {
        std::cout << "\nBitte Ausdruck eingeben (z.B. 34 * 72) oder 'exit': ";
        std::string expr;
        std::getline(std::cin, expr);

        if (!std::cin) break;
        if (expr == "exit" || expr == "quit") break;
        if (expr.empty()) continue;

        // Anfrage an Arduino senden
        if (!writeLine(fd, expr)) {
            std::cerr << "FEHLER: Senden fehlgeschlagen.\n";
            log << zeitstempel() << " - FEHLER: Senden fehlgeschlagen\n";
            continue;
        }
        log << zeitstempel() << " - PC -> Arduino: " << expr << "\n";

        // Antwort lesen: ggf. zuerst "Arduino bereit..." überspringen.
        // Motivation: falls Arduino zwischendurch resetet, kann die Ready-Zeile erneut kommen.
        std::string response;
        bool got = false;

        for (int tries = 0; tries < 3; ++tries) {
            std::string tmp;
            if (!readLineTimeout(fd, tmp, 3000)) break;

            if (DEBUG) std::cout << "[Debug] Zeile vom Arduino: " << tmp << "\n";

            if (isReadyLine(tmp)) {
                if (LOG_READY_LINE) log << zeitstempel() << " - Arduino -> PC: " << tmp << "\n";
                continue; // noch mal lesen
            }

            response = tmp;
            got = true;
            break;
        }

        if (!got) {
            std::cout << "Keine Antwort erhalten\n";
            log << zeitstempel() << " - Arduino -> PC: (keine Antwort)\n";
            continue;
        }

        // Ergebnis anzeigen + loggen
        std::cout << "Antwort vom Arduino: " << response << "\n";
        log << zeitstempel() << " - Arduino -> PC: " << response << "\n";
    }

    // ===== Aufräumen =====
    close(fd);
    log << zeitstempel() << " - PC-Programm beendet\n";
    return 0;
}