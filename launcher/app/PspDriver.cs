// A PSP on the USB cable for the game's Portable Garage: gives it Windows' own WinUSB driver (--psp-driver), with no window.
using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Security.Principal;
using System.Text;

namespace Gt5Launcher
{
    // A PSP whose game offers the link to a PS3 is a USB device no driver of Windows feels responsible for. Windows has one for such
    // devices, "WinUsb Device" (winusb.inf, signed by Microsoft, part of Windows), but gives it by itself only to those that ask for it.
    // This does what Device Manager does for "Let me pick from a list": it picks that driver for the one device 054C:01CB. Nothing is
    // downloaded, no certificate is made, no other device is touched. It needs administrator rights: the game starts it with Windows'
    // question when it finds a PSP without the driver (psp_usb_host.c). To undo it: Device Manager > WinUsb Device > Uninstall.
    //
    // --psp-driver          0 = the PSP has the driver, 1 = no PSP there, 2 = no administrator rights, 3 = Windows' driver wasn't found,
    //                       4 = Windows refused, 5 = something else went wrong
    // --psp-driver check    changes nothing: 0 = Windows' driver is there to be picked, else 3
    static class PspDriver
    {
        const string Device = "USB\\VID_054C&PID_01CB";
        const string DriverId = "USB\\MS_COMP_WINUSB";                        // the generic entry of winusb.inf; its name is translated, this isn't
        const string Interface = "{5b1c1f1a-9a3e-4c55-8d2f-475435505350}";     // what psp_usb_host.c opens the PSP by
        static Guid usbDevice = new Guid("88bae032-5a81-49f0-bc3d-a4ff138216d6");   // the class "Universal Serial Bus devices"

        [StructLayout(LayoutKind.Sequential)]
        struct DevInfo { public int cbSize; public Guid ClassGuid; public uint DevInst; public IntPtr Reserved; }
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct InstallParams
        {
            public int cbSize; public uint Flags, FlagsEx; public IntPtr Parent, Handler, Context, Queue; public UIntPtr ClassReserved; public uint Reserved;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string DriverPath;
        }
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct DrvInfo
        {
            public int cbSize; public uint DriverType; public UIntPtr Reserved;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 256)] public string Description;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 256)] public string MfgName;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 256)] public string ProviderName;
            public System.Runtime.InteropServices.ComTypes.FILETIME Date; public ulong Version;
        }

        const string Setup = "setupapi.dll";
        [DllImport(Setup, CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr SetupDiGetClassDevsW(IntPtr guid, string enumerator, IntPtr parent, uint flags);
        [DllImport(Setup, SetLastError = true)] static extern IntPtr SetupDiCreateDeviceInfoList(ref Guid guid, IntPtr parent);
        [DllImport(Setup, SetLastError = true)] static extern bool SetupDiDestroyDeviceInfoList(IntPtr set);
        [DllImport(Setup, SetLastError = true)] static extern bool SetupDiEnumDeviceInfo(IntPtr set, uint index, ref DevInfo dev);
        [DllImport(Setup, CharSet = CharSet.Unicode, SetLastError = true)] static extern bool SetupDiGetDeviceRegistryPropertyW(IntPtr set, ref DevInfo dev, uint prop, IntPtr type, byte[] buf, int size, IntPtr need);
        [DllImport(Setup, CharSet = CharSet.Unicode, SetLastError = true)] static extern bool SetupDiSetDeviceRegistryPropertyW(IntPtr set, ref DevInfo dev, uint prop, byte[] buf, int size);
        [DllImport(Setup, CharSet = CharSet.Unicode, SetLastError = true)] static extern bool SetupDiGetDeviceInstallParamsW(IntPtr set, IntPtr dev, ref InstallParams p);
        [DllImport(Setup, CharSet = CharSet.Unicode, SetLastError = true)] static extern bool SetupDiSetDeviceInstallParamsW(IntPtr set, IntPtr dev, ref InstallParams p);
        [DllImport(Setup, SetLastError = true)] static extern bool SetupDiBuildDriverInfoList(IntPtr set, IntPtr dev, uint type);
        [DllImport(Setup, CharSet = CharSet.Unicode, SetLastError = true)] static extern bool SetupDiEnumDriverInfoW(IntPtr set, IntPtr dev, uint type, uint index, ref DrvInfo drv);
        [DllImport(Setup, CharSet = CharSet.Unicode, SetLastError = true)] static extern bool SetupDiGetDriverInfoDetailW(IntPtr set, IntPtr dev, ref DrvInfo drv, IntPtr detail, int size, out int need);
        [DllImport(Setup, CharSet = CharSet.Unicode, SetLastError = true)] static extern bool SetupDiSetSelectedDriverW(IntPtr set, IntPtr dev, ref DrvInfo drv);
        [DllImport(Setup, SetLastError = true)] static extern IntPtr SetupDiCreateDevRegKeyW(IntPtr set, ref DevInfo dev, uint scope, uint profile, uint type, IntPtr inf, IntPtr section);
        [DllImport("newdev.dll", SetLastError = true)] static extern bool DiInstallDevice(IntPtr parent, IntPtr set, IntPtr dev, ref DrvInfo drv, uint flags, out bool reboot);
        [DllImport("advapi32.dll", CharSet = CharSet.Unicode)] static extern int RegSetValueExW(IntPtr key, string name, int reserved, uint type, byte[] data, int size);
        [DllImport("advapi32.dll")] static extern int RegCloseKey(IntPtr key);

        static readonly IntPtr None = new IntPtr(-1);
        const uint HardwareId = 1, Service = 4, ClassGuidProp = 8, ClassDrivers = 1;

        public static int Run(string[] args)
        {
            try { return args.Length > 1 && args[1] == "check" ? Check() : Install(); }
            catch (Exception) { return 5; }
        }

        static bool Admin() { using (var me = WindowsIdentity.GetCurrent()) return new WindowsPrincipal(me).IsInRole(WindowsBuiltInRole.Administrator); }

        static string Property(IntPtr set, ref DevInfo dev, uint prop)
        {
            var b = new byte[4096];
            return SetupDiGetDeviceRegistryPropertyW(set, ref dev, prop, IntPtr.Zero, b, b.Length, IntPtr.Zero) ? Encoding.Unicode.GetString(b) : "";
        }

        // Windows' WinUSB driver in the list for this device, or for none at all (the check).
        static bool Pick(IntPtr set, IntPtr dev, out DrvInfo found)
        {
            found = new DrvInfo();
            var p = new InstallParams { cbSize = Marshal.SizeOf(typeof(InstallParams)) };
            if (!SetupDiGetDeviceInstallParamsW(set, dev, ref p)) return false;
            p.Flags |= 0x00010000;                        // DI_ENUMSINGLEINF: only the file below
            p.FlagsEx |= 0x00000800;                      // DI_FLAGSEX_ALLOWEXCLUDEDDRVS
            p.DriverPath = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows), "INF\\winusb.inf");
            if (!File.Exists(p.DriverPath) || !SetupDiSetDeviceInstallParamsW(set, dev, ref p) || !SetupDiBuildDriverInfoList(set, dev, ClassDrivers)) return false;
            for (uint i = 0; ; i++)
            {
                var d = new DrvInfo { cbSize = Marshal.SizeOf(typeof(DrvInfo)) };
                if (!SetupDiEnumDriverInfoW(set, dev, ClassDrivers, i, ref d)) return false;
                if (DriverIds(set, dev, ref d).IndexOf(DriverId, StringComparison.OrdinalIgnoreCase) >= 0) { found = d; return true; }
            }
        }

        // SP_DRVINFO_DETAIL_DATA_W, read by place: section, file and description, then the hardware ids.
        static string DriverIds(IntPtr set, IntPtr dev, ref DrvInfo d)
        {
            int need, ids = 16 + 2 * IntPtr.Size + 2 * (256 + 260 + 256);       // 32-bit: 24 bytes before the texts, 64-bit: 32
            SetupDiGetDriverInfoDetailW(set, dev, ref d, IntPtr.Zero, 0, out need);
            if (need <= ids) return "";
            IntPtr m = Marshal.AllocHGlobal(need + 16);
            try
            {
                Marshal.WriteInt32(m, IntPtr.Size == 8 ? 1584 : 1570);          // its cbSize
                if (!SetupDiGetDriverInfoDetailW(set, dev, ref d, m, need, out need)) return "";
                return Marshal.PtrToStringUni(IntPtr.Add(m, ids), (need - ids) / 2).Replace('\0', ' ');
            }
            finally { Marshal.FreeHGlobal(m); }
        }

        static int Check()
        {
            IntPtr set = SetupDiCreateDeviceInfoList(ref usbDevice, IntPtr.Zero);
            if (set == None) return 5;
            DrvInfo d;
            try { return Pick(set, IntPtr.Zero, out d) ? 0 : 3; }
            finally { SetupDiDestroyDeviceInfoList(set); }
        }

        static int Install()
        {
            IntPtr set = SetupDiGetClassDevsW(IntPtr.Zero, "USB", IntPtr.Zero, 0x2 | 0x4);      // plugged in, of every class
            if (set == None) return 5;
            IntPtr one = IntPtr.Zero;
            try
            {
                var dev = new DevInfo { cbSize = Marshal.SizeOf(typeof(DevInfo)) };
                bool there = false;
                for (uint i = 0; !there && SetupDiEnumDeviceInfo(set, i, ref dev); i++)
                    there = Property(set, ref dev, HardwareId).IndexOf(Device, StringComparison.OrdinalIgnoreCase) >= 0;
                if (!there) return 1;
                if (Property(set, ref dev, Service).TrimEnd('\0').Equals("WinUSB", StringComparison.OrdinalIgnoreCase)) return 0;
                if (!Admin()) return 2;

                // The list of drivers goes by the device's class, and an unknown device has none.
                byte[] cls = Encoding.Unicode.GetBytes(usbDevice.ToString("B") + "\0");
                if (!SetupDiSetDeviceRegistryPropertyW(set, ref dev, ClassGuidProp, cls, cls.Length)) return 4;
                one = Marshal.AllocHGlobal(Marshal.SizeOf(typeof(DevInfo)));
                Marshal.StructureToPtr(dev, one, false);
                DrvInfo drv;
                if (!Pick(set, one, out drv)) return 3;

                // The name the game opens it by; WinUSB reads it when it starts.
                IntPtr key = SetupDiCreateDevRegKeyW(set, ref dev, 1, 0, 1, IntPtr.Zero, IntPtr.Zero);   // everywhere, the device's own key
                if (key != None)
                {
                    byte[] names = Encoding.Unicode.GetBytes(Interface + "\0\0");
                    RegSetValueExW(key, "DeviceInterfaceGUIDs", 0, 7, names, names.Length);
                    RegCloseKey(key);
                }
                bool reboot;
                if (!SetupDiSetSelectedDriverW(set, one, ref drv)) return 4;
                return DiInstallDevice(IntPtr.Zero, set, one, ref drv, 0x2, out reboot) ? 0 : 4;         // no closing page of Windows'
            }
            finally
            {
                if (one != IntPtr.Zero) Marshal.FreeHGlobal(one);
                SetupDiDestroyDeviceInfoList(set);
            }
        }
    }
}
