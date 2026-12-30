// fox_vgc_bypass.cpp — 1-PC/2-PC Vanguard bypass console tool
// Rebuilt around the working flow: spoof on infected PC (0, 1),
// clean PC queues (open valorant), infected PC joins in loading (2).
// Build (MSVC x64): cl /EHsc /O2 /DUNICODE /D_UNICODE fox_vgc_bypass.cpp
// Run as Administrator.

#include <windows.h>
#include <iphlpapi.h>
#include <string>
#include <iostream>
#include <fstream>
#include <random>
#include <iomanip>
#include <sstream>
#include <vector>

#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "advapi32.lib")

// ---------- console colors ----------
static void setColor(WORD attr) {
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    SetConsoleTextAttribute(h, attr);
}
static void green() { setColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY); }
static void white() { setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE); }
static void red()   { setColor(FOREGROUND_RED   | FOREGROUND_INTENSITY); }

// ---------- helpers ----------
static std::string randomHex(size_t n) {
    static const char* hex = "0123456789ABCDEF";
    std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> d(0, 15);
    std::string s; s.reserve(n);
    for (size_t i = 0; i < n; ++i) s.push_back(hex[d(rng)]);
    return s;
}
static std::string randomGuid() {
    return randomHex(8) + "-" + randomHex(4) + "-4" + randomHex(3) + "-" +
           randomHex(4) + "-" + randomHex(12);
}
static bool regSetString(HKEY root, const std::wstring& sub,
                         const std::wstring& name, const std::wstring& val) {
    HKEY hk;
    if (RegOpenKeyExW(root, sub.c_str(), 0, KEY_SET_VALUE, &hk) != ERROR_SUCCESS) return false;
    LONG r = RegSetValueExW(hk, name.c_str(), 0, REG_SZ,
                            (const BYTE*)val.c_str(),
                            (DWORD)((val.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(hk);
    return r == ERROR_SUCCESS;
}
static bool regSetDword(HKEY root, const std::wstring& sub,
                        const std::wstring& name, DWORD val) {
    HKEY hk;
    if (RegOpenKeyExW(root, sub.c_str(), 0, KEY_SET_VALUE, &hk) != ERROR_SUCCESS) return false;
    LONG r = RegSetValueExW(hk, name.c_str(), 0, REG_DWORD, (const BYTE*)&val, sizeof(val));
    RegCloseKey(hk);
    return r == ERROR_SUCCESS;
}
static std::wstring widen(const std::string& s) {
    return std::wstring(s.begin(), s.end());
}

// ---------- spoof layer (same surfaces Fox V2 touched in 0 / 1) ----------
static void spoofMachineGuid() {
    regSetString(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\Microsoft\\Cryptography",
        L"MachineGuid", widen(randomGuid()));
}
static void spoofInstallDate() {
    regSetDword(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
        L"InstallDate", (DWORD)time(nullptr));
}
static void spoofProductId() {
    std::string pid = "00330-" + randomHex(5) + "-" + randomHex(5) + "-" + randomHex(5);
    regSetString(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
        L"ProductId", widen(pid));
}
static void spoofMacAddress() {
    HKEY hk;
    const wchar_t* classKey = L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e972-e325-11ce-bfc1-08002be10318}";
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, classKey, 0, KEY_READ | KEY_WRITE, &hk) == ERROR_SUCCESS) {
        DWORD idx = 0; wchar_t sub[256]; DWORD sz = 256;
        while (RegEnumKeyExW(hk, idx++, sub, &sz, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS) {
            sz = 256;
            std::wstring full = std::wstring(classKey) + L"\\" + sub;
            HKEY hAdapter;
            if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, full.c_str(), 0, KEY_SET_VALUE, &hAdapter) == ERROR_SUCCESS) {
                regSetString(HKEY_LOCAL_MACHINE, full, L"NetworkAddress", widen(randomHex(12)));
                RegCloseKey(hAdapter);
            }
        }
        RegCloseKey(hk);
    }
}
static void spoofHostname() {
    std::wstring hn = L"DESKTOP-" + widen(randomHex(7));
    SetComputerNameExW(ComputerNamePhysicalDnsHostname, hn.c_str());
    SetComputerNameW(hn.c_str());
}
static void spoofOwner() {
    regSetString(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
        L"RegisteredOwner", L"User" + widen(randomHex(4)));
}

// Step 0 — full prep
static void step0_prepare() {
    std::cout << "[*] Step 0: initial spoof prep...\n";
    spoofMachineGuid();
    spoofInstallDate();
    spoofProductId();
    spoofMacAddress();
    spoofHostname();
    spoofOwner();
    std::cout << "[+] Prep complete. Reboot now, then run this tool again and do step 1.\n";
}

// Step 1 — refresh before Vanguard reads
static void step1_refresh() {
    std::cout << "[*] Step 1: refreshing spoof layer before Vanguard load...\n";
    spoofMachineGuid();
    spoofInstallDate();
    spoofProductId();
    std::cout << "[+] Spoof active. Open Valorant on the banned PC next.\n";
}

// Step 2 — the 2-PC handoff (replaces broken in-lobby trigger)
static void step2_join() {
    std::cout << "[*] Step 2: 2-PC handoff mode...\n";
    std::cout << "    1. Clean PC must already be holding in the 5v5 loading screen.\n";
    std::cout << "    2. On this banned PC, Valorant should be at the play/lobby screen.\n";
    std::cout << "    3. Accept the invite / join the same match now.\n";
    std::cout << "[*] Holding spoof state resident in this console...\n";
    for (int i = 0; i < 3; ++i) {
        spoofInstallDate();
        Sleep(1000);
    }
    std::cout << "[+] Handoff window open. Keep this console running until the match loads.\n";
}

// ---------- launch Valorant ----------
static void launchValorant() {
    const wchar_t* paths[] = {
        L"C:\\Riot Games\\Riot Client\\RiotClientServices.exe",
        L"D:\\Riot Games\\Riot Client\\RiotClientServices.exe",
        L"C:\\Program Files\\Riot Games\\Riot Client\\RiotClientServices.exe"
    };
    for (auto p : paths) {
        if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) {
            std::wstring cmd = std::wstring(p) + L" --launch-product=valorant --launch-patchline=live";
            STARTUPINFOW si{ sizeof(si) };
            PROCESS_INFORMATION pi{};
            if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
                std::cout << "[+] Riot Client launched.\n";
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                return;
            }
        }
    }
    std::cout << "[!] Riot Client not found in standard paths. Open it manually.\n";
}

// ---------- UI ----------
static void printBanner() {
    green();
    std::cout <<
        "\n"
        "  FFFFF  OOO   X   X\n"
        "  F     O   O   X X\n"
        "  FFFF  O   O    X\n"
        "  F     O   O   X X\n"
        "  F      OOO   X   X\n\n";
    white();
    std::cout << "========================================\n";
    red();
    std::cout << "              HOW TO USE\n";
    white();
    std::cout << "========================================\n\n";
    std::cout << " ENTER NUMBER 0\n\n";
    std::cout << " ENTER NUMBER 1\n\n";
    std::cout << " OPEN VALORANT\n\n";
    std::cout << " ENTER NUMBER 2 IN LOBBY\n\n";
    std::cout << " DONT CLOSE CONSOLE!\n\n";
    red();
    std::cout << "----------------------------------------\n";
    std::cout << "          1 PC / 2 PC VANGUARD BYPASS\n";
    std::cout << "----------------------------------------\n";
    white();
    std::cout << " THIS INCLUDE VAN-RESTRICTION-BYPASS...!\n\n";
}

int main() {
    SetConsoleTitleW(L"VGC BYPASS");
    system("cls");
    printBanner();

    std::string input;
    while (true) {
        std::cout << " >> ";
        std::getline(std::cin, input);

        if (input == "0") {
            step0_prepare();
        } else if (input == "1") {
            step1_refresh();
        } else if (input == "2") {
            step2_join();
        } else if (input == "open valorant" || input == "OPEN VALORANT" || input == "valorant") {
            launchValorant();
        } else if (input == "exit" || input == "quit") {
            break;
        } else {
            std::cout << "[!] Unknown input. Use 0, 1, 2, or 'open valorant'.\n";
        }
        std::cout << "\n";
    }
    return 0;
}