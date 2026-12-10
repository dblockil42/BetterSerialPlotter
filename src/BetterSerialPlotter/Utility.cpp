#include <BetterSerialPlotter/Utility.hpp>
#include <Mahi/Gui.hpp>
#include <iostream>
#include <algorithm>
#include <system_error>

#if defined(WIN32)
#include <Windows.h>
#include <setupapi.h>
#include <devguid.h>
#else
    #include <filesystem>
    namespace fs = std::filesystem;
#endif

namespace bsp{
#if defined(WIN32)
std::vector<int> get_serial_ports() //added function to find the present serial 
{
    char lpTargetPath[5000]; // buffer to store the path of the COMPORTS
    // bool gotPort = false; // in case the port is not found
    std::vector<int> port_nums;

    for (int i = 0; i < 255; i++) // checking ports from COM0 to COM255
    {
        std::string str = "COM" + std::to_string(i); // converting to COM0, COM1, COM2
        DWORD test = QueryDosDevice(str.c_str(), lpTargetPath, 5000);

        // Test the return value and error if any
        if (test != 0) //QueryDosDevice returns zero if it didn't find an object
        {
            port_nums.push_back(i-1);
            // std::cout << str << ": " << lpTargetPath << std::endl;
            // gotPort = true;
        }

        if (::GetLastError() == ERROR_INSUFFICIENT_BUFFER)
        {
        }
    }

    return port_nums;
}
#elif defined(__APPLE__)
std::vector<std::string> get_serial_ports() //added function to find the present serial 
{
    std::vector<std::string> port_nums;
    std::string usb_string = "tty.";

    std::string path = "/dev/";
    for (const auto & entry : fs::directory_iterator(path)){
        if (entry.path().filename().generic_string().find(usb_string) != std::string::npos) {
            std::string fp = entry.path().filename().generic_string();
            port_nums.push_back(fp);
        }
    }
        
    return port_nums;
}
#else
std::vector<int> get_serial_ports() //added function to find the present serial 
{
// char *comports[RS232_PORTNR]={"/dev/ttyS0","/dev/ttyS1","/dev/ttyS2","/dev/ttyS3","/dev/ttyS4","/dev/ttyS5",
//                        "/dev/ttyS6","/dev/ttyS7","/dev/ttyS8","/dev/ttyS9","/dev/ttyS10","/dev/ttyS11",
//                        "/dev/ttyS12","/dev/ttyS13","/dev/ttyS14","/dev/ttyS15","/dev/ttyUSB0",
//                        "/dev/ttyUSB1","/dev/ttyUSB2","/dev/ttyUSB3","/dev/ttyUSB4","/dev/ttyUSB5",
//                        "/dev/ttyAMA0","/dev/ttyAMA1","/dev/ttyACM0","/dev/ttyACM1",
//                        "/dev/rfcomm0","/dev/rfcomm1","/dev/ircomm0","/dev/ircomm1",
//                        "/dev/cuau0","/dev/cuau1","/dev/cuau2","/dev/cuau3",
//                        "/dev/cuaU0","/dev/cuaU1","/dev/cuaU2","/dev/cuaU3"};

    // these are for searching for each respective type of linux serial connection. The number corresponds
    // to the difference between the number of the type of comport (i.e. ttyUSB1 is 1) in the comports array above
    // and the array where it exists.

    // Each range must match the fixed port table in mahi-com.
    struct SerialRange {
        const char* prefix;
        int offset;
        int count;
    };

    static const SerialRange ranges[] = {
        {"ttyS",    0, 16},
        {"ttyUSB", 16,  6},
        {"ttyAMA", 22,  2},
        {"ttyACM", 24,  2},
        {"rfcomm", 26,  2},
        {"ircomm", 28,  2},
        {"cuau",   30,  4},
        {"cuaU",   34,  4}
    };

    std::vector<int> port_nums;

    std::error_code ec;
    fs::directory_iterator it("/sys/class/tty", ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        const std::string name = it->path().filename().string();

        for (const auto& range : ranges) {
            const std::string prefix = range.prefix;
            if (name.compare(0, prefix.size(), prefix) != 0)
                continue;

            const std::string suffix = name.substr(prefix.size());
            if (suffix.empty() ||
                suffix.find_first_not_of("0123456789") != std::string::npos)
                continue;

            try {
                const int index = std::stoi(suffix);
                if (index < range.count) {
                    std::error_code device_ec;
                    if (fs::exists(fs::path("/dev") / name, device_ec))
                        port_nums.push_back(range.offset + index);
                }
            } catch (const std::exception&) {
                // Ignore unsupported or invalid device numbers.
            }
        }
    }

    std::sort(port_nums.begin(), port_nums.end());
    port_nums.erase(std::unique(port_nums.begin(), port_nums.end()),
                    port_nums.end());

    return port_nums;
}
#endif

#if defined(WIN32)
std::string get_com_port_friendly_name(int port_num){
    std::wstring target_port = L"COM" + std::to_wstring(port_num + 1);

    HDEVINFO hdevinfo = SetupDiGetClassDevsW(&GUID_DEVCLASS_PORTS, 0, 0, DIGCF_PRESENT);
    if (hdevinfo == INVALID_HANDLE_VALUE) return "";

    SP_DEVINFO_DATA devinfo;
    devinfo.cbSize = sizeof(SP_DEVINFO_DATA);

    for (DWORD i = 0; SetupDiEnumDeviceInfo(hdevinfo, i, &devinfo); i++) {
        HKEY hkey = SetupDiOpenDevRegKey(hdevinfo, &devinfo, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ);
        if (hkey && hkey != INVALID_HANDLE_VALUE) {
            WCHAR pn[256];
            DWORD pn_size = sizeof(pn);
            DWORD type = 0;
            if (RegQueryValueExW(hkey, L"PortName", nullptr, &type, (PBYTE)pn, &pn_size) == ERROR_SUCCESS
                && type == REG_SZ && target_port == pn) {
                WCHAR desc[512];
                DWORD desc_size = sizeof(desc);
                if (SetupDiGetDeviceRegistryPropertyW(hdevinfo, &devinfo, SPDRP_FRIENDLYNAME,
                                                       nullptr, (PBYTE)desc, sizeof(desc), nullptr)
                    || SetupDiGetDeviceRegistryPropertyW(hdevinfo, &devinfo, SPDRP_DEVICEDESC,
                                                        nullptr, (PBYTE)desc, sizeof(desc), nullptr)) {
                    RegCloseKey(hkey);
                    SetupDiDestroyDeviceInfoList(hdevinfo);
                    int len = WideCharToMultiByte(CP_UTF8, 0, desc, -1, nullptr, 0, nullptr, nullptr);
                    std::string result(len - 1, 0);
                    WideCharToMultiByte(CP_UTF8, 0, desc, -1, &result[0], len, nullptr, nullptr);
                    return result;
                }
            }
            RegCloseKey(hkey);
        }
    }
    SetupDiDestroyDeviceInfoList(hdevinfo);
    return "";
}
#endif

} // namespace bsp
