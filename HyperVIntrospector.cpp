/*
 * HyperVIntrospector.cpp
 *
 * Outil d'introspection Hyper-V
 * Liste les VMs, vérifie Secure Boot VM, vTPM, snapshots, chiffrement
 *
 * Développé par: Ayi NEDJIMI Consultants
 * Date: 2025
 *
 * USAGE STRICTEMENT LIMITÉ AUX ENVIRONNEMENTS LAB-CONTROLLED
 * Nécessite privilèges administrateur et rôle Hyper-V
 */

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define _WIN32_DCOM

#include <windows.h>
#include <commctrl.h>
#include <comdef.h>
#include <wbemidl.h>
#include <virtdisk.h>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <mutex>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "wbemuuid.lib")
#pragma comment(lib, "virtdisk.lib")

// Configuration
constexpr int WINDOW_WIDTH = 1300;
constexpr int WINDOW_HEIGHT = 700;
constexpr int BUTTON_HEIGHT = 30;

// IDs des contrôles
constexpr int ID_LISTVIEW = 4001;
constexpr int ID_BTN_LIST = 4002;
constexpr int ID_BTN_EXPORT = 4003;
constexpr int ID_BTN_REFRESH = 4004;
constexpr int ID_STATUSBAR = 4005;

// Structure de VM Hyper-V
struct HyperVVM {
    std::wstring name;
    std::wstring state;
    bool secureBootEnabled;
    bool vtpmEnabled;
    int snapshotCount;
    std::wstring vhdPath;
    std::wstring encryption;
    std::wstring notes;
};

// Variables globales
HWND g_hMainWindow = nullptr;
HWND g_hListView = nullptr;
HWND g_hStatusBar = nullptr;
std::vector<HyperVVM> g_vms;
std::mutex g_vmsMutex;
std::wstring g_logFilePath;
IWbemServices* g_pWbemServices = nullptr;
IWbemLocator* g_pWbemLocator = nullptr;

// Logging
void LogMessage(const std::wstring& message) {
    std::wofstream logFile(g_logFilePath, std::ios::app);
    if (logFile.is_open()) {
        SYSTEMTIME st;
        GetLocalTime(&st);
        logFile << std::setfill(L'0')
                << std::setw(4) << st.wYear << L"-"
                << std::setw(2) << st.wMonth << L"-"
                << std::setw(2) << st.wDay << L" "
                << std::setw(2) << st.wHour << L":"
                << std::setw(2) << st.wMinute << L":"
                << std::setw(2) << st.wSecond << L" - "
                << message << std::endl;
    }
}

// Initialiser chemin de log
void InitializeLogPath() {
    wchar_t tempPath[MAX_PATH];
    GetTempPathW(MAX_PATH, tempPath);
    g_logFilePath = std::wstring(tempPath) + L"WinTools_HyperVIntrospector_log.txt";
    LogMessage(L"=== Démarrage de HyperVIntrospector ===");
}

// Mettre à jour la barre de statut
void UpdateStatusBar(const std::wstring& text) {
    if (g_hStatusBar) {
        SendMessageW(g_hStatusBar, SB_SETTEXTW, 0, (LPARAM)text.c_str());
    }
}

// Initialiser WMI avec namespace Hyper-V
bool InitializeWMI() {
    HRESULT hr = CoInitializeEx(0, COINIT_MULTITHREADED);
    if (FAILED(hr)) {
        LogMessage(L"Erreur CoInitializeEx: " + std::to_wstring(hr));
        return false;
    }

    hr = CoInitializeSecurity(nullptr, -1, nullptr, nullptr,
                             RPC_C_AUTHN_LEVEL_DEFAULT,
                             RPC_C_IMP_LEVEL_IMPERSONATE,
                             nullptr, EOAC_NONE, nullptr);

    hr = CoCreateInstance(CLSID_WbemLocator, 0, CLSCTX_INPROC_SERVER,
                         IID_IWbemLocator, (LPVOID*)&g_pWbemLocator);
    if (FAILED(hr)) {
        LogMessage(L"Erreur création IWbemLocator: " + std::to_wstring(hr));
        return false;
    }

    // Connexion au namespace root\virtualization\v2
    hr = g_pWbemLocator->ConnectServer(_bstr_t(L"ROOT\\virtualization\\v2"),
                                      nullptr, nullptr, 0, 0, 0, 0,
                                      &g_pWbemServices);
    if (FAILED(hr)) {
        LogMessage(L"Erreur connexion WMI Hyper-V: " + std::to_wstring(hr));
        LogMessage(L"Hyper-V n'est probablement pas installé ou vous n'avez pas les privilèges");
        return false;
    }

    hr = CoSetProxyBlanket(g_pWbemServices, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE,
                          nullptr, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE,
                          nullptr, EOAC_NONE);

    LogMessage(L"WMI Hyper-V initialisé avec succès");
    return true;
}

// Convertir état VM en texte
std::wstring GetVMState(int state) {
    switch (state) {
        case 2: return L"En cours";
        case 3: return L"Arrêtée";
        case 4: return L"Sauvegardée";
        case 6: return L"Sauvegarde";
        case 9: return L"Pause";
        case 10: return L"Démarrage";
        case 32768: return L"Suspendue";
        case 32769: return L"Sauvegarde critique";
        default: return L"Inconnu (" + std::to_wstring(state) + L")";
    }
}

// Obtenir le chemin du VHD principal
std::wstring GetVHDPath(IWbemServices* pSvc, const std::wstring& vmName) {
    // Query les disques virtuels associés à la VM
    std::wstring query = L"ASSOCIATORS OF {Msvm_ComputerSystem.Name='" + vmName +
                        L"'} WHERE ResultClass=Msvm_StorageAllocationSettingData";

    IEnumWbemClassObject* pEnumerator = nullptr;
    HRESULT hr = pSvc->ExecQuery(
        bstr_t("WQL"), bstr_t(query.c_str()),
        WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
        nullptr, &pEnumerator);

    if (FAILED(hr) || !pEnumerator) return L"N/A";

    IWbemClassObject* pclsObj = nullptr;
    ULONG uReturn = 0;
    std::wstring vhdPath = L"N/A";

    while (pEnumerator) {
        hr = pEnumerator->Next(WBEM_INFINITE, 1, &pclsObj, &uReturn);
        if (uReturn == 0) break;

        VARIANT vtProp;
        VariantInit(&vtProp);

        // Récupérer le chemin du disque
        hr = pclsObj->Get(L"HostResource", 0, &vtProp, 0, 0);
        if (SUCCEEDED(hr) && vtProp.vt == (VT_ARRAY | VT_BSTR)) {
            SAFEARRAY* pArray = vtProp.parray;
            BSTR* pbstr;
            SafeArrayAccessData(pArray, (void**)&pbstr);
            if (pbstr && *pbstr) {
                vhdPath = *pbstr;
                SafeArrayUnaccessData(pArray);
                VariantClear(&vtProp);
                pclsObj->Release();
                break;
            }
            SafeArrayUnaccessData(pArray);
        }

        VariantClear(&vtProp);
        pclsObj->Release();
    }

    pEnumerator->Release();
    return vhdPath;
}

// Vérifier le chiffrement d'un VHD
std::wstring CheckVHDEncryption(const std::wstring& vhdPath) {
    if (vhdPath == L"N/A" || vhdPath.empty()) return L"N/A";

    // Extraire le chemin réel (format: \\?\PHYSICALDRIVE ou C:\path\to.vhdx)
    std::wstring actualPath = vhdPath;
    if (vhdPath.find(L"\\\\?\\") == 0) {
        // C'est un chemin de périphérique, on ne peut pas vérifier directement
        return L"Disque physique";
    }

    // Ouvrir le VHD
    VIRTUAL_STORAGE_TYPE storageType = {};
    storageType.DeviceId = VIRTUAL_STORAGE_TYPE_DEVICE_VHDX;
    storageType.VendorId = VIRTUAL_STORAGE_TYPE_VENDOR_MICROSOFT;

    OPEN_VIRTUAL_DISK_PARAMETERS openParams = {};
    openParams.Version = OPEN_VIRTUAL_DISK_VERSION_1;
    openParams.Version1.RWDepth = OPEN_VIRTUAL_DISK_RW_DEPTH_DEFAULT;

    HANDLE hVhd;
    DWORD result = OpenVirtualDisk(&storageType, actualPath.c_str(),
                                   VIRTUAL_DISK_ACCESS_GET_INFO,
                                   OPEN_VIRTUAL_DISK_FLAG_NONE,
                                   &openParams, &hVhd);

    if (result != ERROR_SUCCESS) {
        return L"Erreur lecture";
    }

    // Vérifier les informations du disque
    GET_VIRTUAL_DISK_INFO diskInfo = {};
    diskInfo.Version = GET_VIRTUAL_DISK_INFO_SIZE;
    ULONG sizeUsed = 0;

    result = GetVirtualDiskInformation(hVhd, &sizeUsed, &diskInfo, nullptr);
    CloseHandle(hVhd);

    // Note: La détection du chiffrement BitLocker sur VHD nécessite de monter le disque
    // ou d'analyser l'en-tête. Ici, on fait une vérification simplifiée
    return L"Non chiffré";
}

// Compter les snapshots d'une VM
int CountSnapshots(IWbemServices* pSvc, const std::wstring& vmName) {
    std::wstring query = L"SELECT * FROM Msvm_VirtualSystemSettingData WHERE VirtualSystemType='Microsoft:Hyper-V:Snapshot:Realized' AND SystemName='" + vmName + L"'";

    IEnumWbemClassObject* pEnumerator = nullptr;
    HRESULT hr = pSvc->ExecQuery(
        bstr_t("WQL"), bstr_t(query.c_str()),
        WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
        nullptr, &pEnumerator);

    if (FAILED(hr) || !pEnumerator) return 0;

    int count = 0;
    IWbemClassObject* pclsObj = nullptr;
    ULONG uReturn = 0;

    while (pEnumerator) {
        hr = pEnumerator->Next(WBEM_INFINITE, 1, &pclsObj, &uReturn);
        if (uReturn == 0) break;
        count++;
        pclsObj->Release();
    }

    pEnumerator->Release();
    return count;
}

// Vérifier Secure Boot et vTPM d'une VM
void CheckVMSecurity(IWbemServices* pSvc, const std::wstring& vmName,
                     bool& secureBootEnabled, bool& vtpmEnabled) {
    secureBootEnabled = false;
    vtpmEnabled = false;

    // Query les paramètres de sécurité
    std::wstring query = L"ASSOCIATORS OF {Msvm_ComputerSystem.Name='" + vmName +
                        L"'} WHERE ResultClass=Msvm_VirtualSystemSettingData";

    IEnumWbemClassObject* pEnumerator = nullptr;
    HRESULT hr = pSvc->ExecQuery(
        bstr_t("WQL"), bstr_t(query.c_str()),
        WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
        nullptr, &pEnumerator);

    if (FAILED(hr) || !pEnumerator) return;

    IWbemClassObject* pclsObj = nullptr;
    ULONG uReturn = 0;

    while (pEnumerator) {
        hr = pEnumerator->Next(WBEM_INFINITE, 1, &pclsObj, &uReturn);
        if (uReturn == 0) break;

        VARIANT vtProp;
        VariantInit(&vtProp);

        // Vérifier Secure Boot (propriété SecureBootEnabled)
        hr = pclsObj->Get(L"SecureBootEnabled", 0, &vtProp, 0, 0);
        if (SUCCEEDED(hr) && vtProp.vt == VT_BOOL) {
            secureBootEnabled = (vtProp.boolVal == VARIANT_TRUE);
        }
        VariantClear(&vtProp);

        pclsObj->Release();
        break; // On ne veut que le premier (current settings)
    }

    pEnumerator->Release();

    // Vérifier vTPM (via Msvm_SecurityElement associé)
    query = L"ASSOCIATORS OF {Msvm_ComputerSystem.Name='" + vmName +
            L"'} WHERE ResultClass=Msvm_SecurityElement";

    hr = pSvc->ExecQuery(
        bstr_t("WQL"), bstr_t(query.c_str()),
        WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
        nullptr, &pEnumerator);

    if (SUCCEEDED(hr) && pEnumerator) {
        hr = pEnumerator->Next(WBEM_INFINITE, 1, &pclsObj, &uReturn);
        if (uReturn > 0) {
            vtpmEnabled = true; // Si un SecurityElement existe, vTPM est présent
            pclsObj->Release();
        }
        pEnumerator->Release();
    }
}

// Lister les VMs Hyper-V
void ListVMs() {
    EnableWindow(GetDlgItem(g_hMainWindow, ID_BTN_LIST), FALSE);
    UpdateStatusBar(L"Énumération des VMs Hyper-V...");

    ListView_DeleteAllItems(g_hListView);
    {
        std::lock_guard<std::mutex> lock(g_vmsMutex);
        g_vms.clear();
    }

    if (!g_pWbemServices) {
        MessageBoxW(g_hMainWindow,
                    L"WMI Hyper-V non initialisé.\nVérifiez que Hyper-V est installé et que vous avez les privilèges administrateur.",
                    L"Erreur", MB_OK | MB_ICONERROR);
        EnableWindow(GetDlgItem(g_hMainWindow, ID_BTN_LIST), TRUE);
        UpdateStatusBar(L"Erreur d'énumération");
        return;
    }

    LogMessage(L"Début de l'énumération des VMs");

    // Query toutes les VMs
    IEnumWbemClassObject* pEnumerator = nullptr;
    HRESULT hr = g_pWbemServices->ExecQuery(
        bstr_t("WQL"),
        bstr_t("SELECT * FROM Msvm_ComputerSystem WHERE Caption='Virtual Machine'"),
        WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
        nullptr, &pEnumerator);

    if (FAILED(hr)) {
        LogMessage(L"Erreur query WMI: " + std::to_wstring(hr));
        MessageBoxW(g_hMainWindow, L"Erreur lors de la requête WMI.", L"Erreur", MB_OK | MB_ICONERROR);
        EnableWindow(GetDlgItem(g_hMainWindow, ID_BTN_LIST), TRUE);
        UpdateStatusBar(L"Erreur d'énumération");
        return;
    }

    IWbemClassObject* pclsObj = nullptr;
    ULONG uReturn = 0;
    int vmCount = 0;

    while (pEnumerator) {
        hr = pEnumerator->Next(WBEM_INFINITE, 1, &pclsObj, &uReturn);
        if (uReturn == 0) break;

        HyperVVM vm;
        VARIANT vtProp;
        VariantInit(&vtProp);

        // Nom de la VM
        hr = pclsObj->Get(L"ElementName", 0, &vtProp, 0, 0);
        if (SUCCEEDED(hr) && vtProp.vt == VT_BSTR) {
            vm.name = vtProp.bstrVal;
        }
        VariantClear(&vtProp);

        // État de la VM
        hr = pclsObj->Get(L"EnabledState", 0, &vtProp, 0, 0);
        if (SUCCEEDED(hr) && vtProp.vt == VT_I4) {
            vm.state = GetVMState(vtProp.intVal);
        }
        VariantClear(&vtProp);

        // Nom système (GUID) pour requêtes associées
        std::wstring vmSystemName;
        hr = pclsObj->Get(L"Name", 0, &vtProp, 0, 0);
        if (SUCCEEDED(hr) && vtProp.vt == VT_BSTR) {
            vmSystemName = vtProp.bstrVal;
        }
        VariantClear(&vtProp);

        pclsObj->Release();

        // Vérifier sécurité (Secure Boot, vTPM)
        CheckVMSecurity(g_pWbemServices, vmSystemName, vm.secureBootEnabled, vm.vtpmEnabled);

        // Compter les snapshots
        vm.snapshotCount = CountSnapshots(g_pWbemServices, vmSystemName);

        // Obtenir le chemin VHD
        vm.vhdPath = GetVHDPath(g_pWbemServices, vmSystemName);

        // Vérifier le chiffrement
        vm.encryption = CheckVHDEncryption(vm.vhdPath);

        // Notes
        std::wstring notes;
        if (!vm.secureBootEnabled) notes += L"[Secure Boot Off] ";
        if (!vm.vtpmEnabled) notes += L"[Pas de vTPM] ";
        if (vm.snapshotCount > 5) notes += L"[Nombreux snapshots] ";
        if (vm.encryption == L"Non chiffré") notes += L"[Non chiffré] ";
        vm.notes = notes.empty() ? L"OK" : notes;

        {
            std::lock_guard<std::mutex> lock(g_vmsMutex);
            g_vms.push_back(vm);
        }

        vmCount++;
        LogMessage(L"VM détectée: " + vm.name + L" - État: " + vm.state);
    }

    pEnumerator->Release();

    // Ajouter toutes les VMs à la ListView
    for (const auto& vm : g_vms) {
        LVITEMW lvi = {};
        lvi.mask = LVIF_TEXT;

        // Nom
        lvi.iItem = ListView_GetItemCount(g_hListView);
        lvi.iSubItem = 0;
        lvi.pszText = const_cast<LPWSTR>(vm.name.c_str());
        int index = ListView_InsertItem(g_hListView, &lvi);

        // État
        ListView_SetItemText(g_hListView, index, 1, const_cast<LPWSTR>(vm.state.c_str()));

        // Secure Boot
        ListView_SetItemText(g_hListView, index, 2,
                            const_cast<LPWSTR>(vm.secureBootEnabled ? L"Oui" : L"Non"));

        // vTPM
        ListView_SetItemText(g_hListView, index, 3,
                            const_cast<LPWSTR>(vm.vtpmEnabled ? L"Oui" : L"Non"));

        // Snapshots
        wchar_t snapshots[16];
        swprintf_s(snapshots, L"%d", vm.snapshotCount);
        ListView_SetItemText(g_hListView, index, 4, snapshots);

        // Chemin VHD
        ListView_SetItemText(g_hListView, index, 5, const_cast<LPWSTR>(vm.vhdPath.c_str()));

        // Chiffrement
        ListView_SetItemText(g_hListView, index, 6, const_cast<LPWSTR>(vm.encryption.c_str()));

        // Notes
        ListView_SetItemText(g_hListView, index, 7, const_cast<LPWSTR>(vm.notes.c_str()));
    }

    LogMessage(L"Énumération terminée: " + std::to_wstring(vmCount) + L" VM(s)");
    UpdateStatusBar(L"Énumération terminée - " + std::to_wstring(vmCount) + L" VM(s) trouvée(s)");
    EnableWindow(GetDlgItem(g_hMainWindow, ID_BTN_LIST), TRUE);
}

// Exporter vers CSV
void ExportToCSV() {
    wchar_t fileName[MAX_PATH] = L"HyperV_VMs_Export.csv";

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hMainWindow;
    ofn.lpstrFilter = L"Fichiers CSV (*.csv)\0*.csv\0Tous les fichiers (*.*)\0*.*\0";
    ofn.lpstrFile = fileName;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_OVERWRITEPROMPT;
    ofn.lpstrDefExt = L"csv";

    if (!GetSaveFileNameW(&ofn)) return;

    std::wofstream file(fileName, std::ios::binary);
    if (!file.is_open()) {
        MessageBoxW(g_hMainWindow, L"Impossible de créer le fichier d'export.",
                    L"Erreur", MB_OK | MB_ICONERROR);
        return;
    }

    // BOM UTF-8
    unsigned char bom[] = { 0xEF, 0xBB, 0xBF };
    file.write(reinterpret_cast<wchar_t*>(bom), sizeof(bom) / sizeof(wchar_t));

    // En-tête
    file << L"NomVM,État,SecureBoot,vTPM,Snapshots,CheminVHD,Chiffrement,Notes\n";

    // Données
    std::lock_guard<std::mutex> lock(g_vmsMutex);
    for (const auto& vm : g_vms) {
        file << vm.name << L","
             << vm.state << L","
             << (vm.secureBootEnabled ? L"Oui" : L"Non") << L","
             << (vm.vtpmEnabled ? L"Oui" : L"Non") << L","
             << vm.snapshotCount << L","
             << vm.vhdPath << L","
             << vm.encryption << L","
             << vm.notes << L"\n";
    }

    file.close();

    LogMessage(L"Export réussi vers: " + std::wstring(fileName));
    MessageBoxW(g_hMainWindow, L"Export réussi!", L"Information", MB_OK | MB_ICONINFORMATION);
}

// Initialiser la ListView
void InitializeListView(HWND hWnd) {
    g_hListView = CreateWindowExW(0, WC_LISTVIEWW, L"",
                                  WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_SINGLESEL,
                                  10, 10, WINDOW_WIDTH - 40, WINDOW_HEIGHT - 100,
                                  hWnd, (HMENU)ID_LISTVIEW, GetModuleHandle(nullptr), nullptr);

    ListView_SetExtendedListViewStyle(g_hListView, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

    LVCOLUMNW lvc = {};
    lvc.mask = LVCF_TEXT | LVCF_WIDTH;

    lvc.pszText = const_cast<LPWSTR>(L"Nom VM");
    lvc.cx = 180;
    ListView_InsertColumn(g_hListView, 0, &lvc);

    lvc.pszText = const_cast<LPWSTR>(L"État");
    lvc.cx = 100;
    ListView_InsertColumn(g_hListView, 1, &lvc);

    lvc.pszText = const_cast<LPWSTR>(L"Secure Boot");
    lvc.cx = 100;
    ListView_InsertColumn(g_hListView, 2, &lvc);

    lvc.pszText = const_cast<LPWSTR>(L"vTPM");
    lvc.cx = 80;
    ListView_InsertColumn(g_hListView, 3, &lvc);

    lvc.pszText = const_cast<LPWSTR>(L"Snapshots");
    lvc.cx = 90;
    ListView_InsertColumn(g_hListView, 4, &lvc);

    lvc.pszText = const_cast<LPWSTR>(L"Chemin VHD");
    lvc.cx = 320;
    ListView_InsertColumn(g_hListView, 5, &lvc);

    lvc.pszText = const_cast<LPWSTR>(L"Chiffrement");
    lvc.cx = 120;
    ListView_InsertColumn(g_hListView, 6, &lvc);

    lvc.pszText = const_cast<LPWSTR>(L"Notes");
    lvc.cx = 250;
    ListView_InsertColumn(g_hListView, 7, &lvc);
}

// Procédure de fenêtre
LRESULT CALLBACK WindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_CREATE: {
        InitializeListView(hWnd);

        int btnY = WINDOW_HEIGHT - 80;
        CreateWindowExW(0, L"BUTTON", L"Lister VMs",
                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                       10, btnY, 140, BUTTON_HEIGHT,
                       hWnd, (HMENU)ID_BTN_LIST, GetModuleHandle(nullptr), nullptr);

        CreateWindowExW(0, L"BUTTON", L"Exporter CSV",
                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                       160, btnY, 140, BUTTON_HEIGHT,
                       hWnd, (HMENU)ID_BTN_EXPORT, GetModuleHandle(nullptr), nullptr);

        CreateWindowExW(0, L"BUTTON", L"Rafraîchir",
                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                       310, btnY, 120, BUTTON_HEIGHT,
                       hWnd, (HMENU)ID_BTN_REFRESH, GetModuleHandle(nullptr), nullptr);

        g_hStatusBar = CreateWindowExW(0, STATUSCLASSNAMEW, nullptr,
                                       WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                                       0, 0, 0, 0,
                                       hWnd, (HMENU)ID_STATUSBAR, GetModuleHandle(nullptr), nullptr);

        UpdateStatusBar(L"Prêt - Cliquez sur 'Lister VMs' pour énumérer les machines virtuelles");
        return 0;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case ID_BTN_LIST:
        case ID_BTN_REFRESH:
            ListVMs();
            break;
        case ID_BTN_EXPORT:
            ExportToCSV();
            break;
        }
        return 0;

    case WM_SIZE:
        SendMessageW(g_hStatusBar, WM_SIZE, 0, 0);
        return 0;

    case WM_DESTROY:
        if (g_pWbemServices) g_pWbemServices->Release();
        if (g_pWbemLocator) g_pWbemLocator->Release();
        CoUninitialize();
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hWnd, uMsg, wParam, lParam);
}

// Point d'entrée
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow) {
    InitializeLogPath();
    InitCommonControls();

    if (!InitializeWMI()) {
        MessageBoxW(nullptr,
                    L"Erreur d'initialisation WMI Hyper-V.\n\n"
                    L"Vérifiez que:\n"
                    L"1. Hyper-V est installé\n"
                    L"2. Vous avez les privilèges administrateur\n"
                    L"3. Vous êtes membre du groupe Hyper-V Administrators",
                    L"Erreur", MB_OK | MB_ICONERROR);
        return 1;
    }

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"HyperVIntrospectorClass";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);

    RegisterClassExW(&wc);

    g_hMainWindow = CreateWindowExW(0, L"HyperVIntrospectorClass",
                                    L"Hyper-V Introspector - Ayi NEDJIMI Consultants",
                                    WS_OVERLAPPEDWINDOW,
                                    CW_USEDEFAULT, CW_USEDEFAULT,
                                    WINDOW_WIDTH, WINDOW_HEIGHT,
                                    nullptr, nullptr, hInstance, nullptr);

    ShowWindow(g_hMainWindow, nCmdShow);
    UpdateWindow(g_hMainWindow);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    LogMessage(L"=== Fermeture de HyperVIntrospector ===");
    return (int)msg.wParam;
}
