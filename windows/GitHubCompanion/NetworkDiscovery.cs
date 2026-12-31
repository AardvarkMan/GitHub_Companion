using System.ComponentModel;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Text;

namespace GitHubCompanion;

internal sealed record AddressChoice(IPAddress Address, string Adapter, NetworkInterfaceType Type)
{
    public override string ToString() => Address.ToString();
    public string Description => $"{Address} — {Adapter} ({Type})";
}

internal sealed record WifiResult(IReadOnlyList<string> Networks, string Status);
internal sealed record WifiEntry(byte[] Ssid, uint BssidCount);
internal sealed record WifiReadResult(IReadOnlyList<WifiEntry> Entries, IReadOnlyList<int> Errors, int InterfaceCount);

internal static class NetworkDiscovery
{
    private static readonly UTF8Encoding StrictUtf8 = new(false, true);

    internal static IReadOnlyList<AddressChoice> FindAddresses() =>
        NetworkInterface.GetAllNetworkInterfaces()
            .Where(n => n.OperationalStatus == OperationalStatus.Up && n.NetworkInterfaceType != NetworkInterfaceType.Loopback)
            .SelectMany(n => n.GetIPProperties().UnicastAddresses.Select(a =>
                new AddressChoice(a.Address, SafeAdapterName(n.Name), n.NetworkInterfaceType)))
            .Where(a => IsSuitableAddress(a.Address))
            .Distinct()
            .OrderBy(a => a.Adapter, StringComparer.CurrentCultureIgnoreCase)
            .ThenBy(a => a.Address.ToString(), StringComparer.Ordinal)
            .ToArray();

    internal static bool IsSuitableAddress(IPAddress address)
    {
        if (address.AddressFamily != AddressFamily.InterNetwork) return false;
        var bytes = address.GetAddressBytes();
        return bytes[0] != 0 && bytes[0] != 127 && bytes[0] < 224 &&
               !(bytes[0] == 169 && bytes[1] == 254);
    }

    private static string SafeAdapterName(string name) =>
        new(name.Select(c => char.IsControl(c) || char.GetUnicodeCategory(c) == System.Globalization.UnicodeCategory.Format ? '?' : c).ToArray());

    internal static WifiResult FindNetworks(Func<WifiReadResult>? reader = null)
    {
        try
        {
            var result = (reader ?? ReadAvailableNetworks)();
            int omitted = 0;
            var names = new HashSet<string>(StringComparer.Ordinal);
            foreach (var entry in result.Entries)
            {
                if (entry.BssidCount == 0) continue;
                string? name = DecodeSsid(entry.Ssid);
                if (name is null) { omitted++; continue; }
                names.Add(name);
            }
            string message = result.InterfaceCount == 0 ? "No Wi-Fi adapter found. Enter the SSID manually." :
                result.Errors.Count == result.InterfaceCount ? "No Wi-Fi results are available." :
                names.Count == 0 && result.Errors.Count > 0 ? "No named networks found on accessible adapters." :
                names.Count == 0 ? "No named networks found. Hidden networks can be entered manually." :
                "Showing networks reported by this PC. Hidden networks can be entered manually.";
            if (omitted > 0) message += " Some hidden or unsupported SSIDs were omitted.";
            if (result.Errors.Count > 0) message += " " + WifiError(result.Errors[0], result.Errors.Count < result.InterfaceCount);
            return new WifiResult(names.OrderBy(n => n, StringComparer.CurrentCultureIgnoreCase).ToArray(), message);
        }
        catch (Win32Exception ex)
        {
            return new WifiResult(Array.Empty<string>(), WifiError(ex.NativeErrorCode, false));
        }
    }

    private static string WifiError(int code, bool partial) => code == 5
        ? $"{(partial ? "Some Wi-Fi results are unavailable" : "Wi-Fi results are unavailable")}: Windows denied access. Check Settings > Privacy & security > Location, or enter the SSID manually."
        : $"{(partial ? "Some Wi-Fi adapters could not be read" : "Wi-Fi discovery failed")} (Windows error {code}). Check the Wi-Fi adapter and WLAN service, or enter the SSID manually.";

    internal static string? DecodeSsid(byte[] bytes)
    {
        if (bytes.Length is 0 or > 32) return null;
        try
        {
            string value = StrictUtf8.GetString(bytes);
            return string.IsNullOrWhiteSpace(value) || value.Any(c => char.IsControl(c) ||
                char.GetUnicodeCategory(c) == System.Globalization.UnicodeCategory.Format) ? null : value;
        }
        catch (DecoderFallbackException) { return null; }
    }

    private static WifiReadResult ReadAvailableNetworks()
    {
        uint error = WlanOpenHandle(2, IntPtr.Zero, out _, out var handle);
        if (error != 0) throw new Win32Exception((int)error);
        try
        {
            error = WlanEnumInterfaces(handle, IntPtr.Zero, out var interfaces);
            if (error != 0) throw new Win32Exception((int)error);
            try
            {
                int count = Marshal.ReadInt32(interfaces);
                if (count < 0 || count > 256) throw new InvalidDataException("Invalid Wi-Fi interface count.");
                var entries = new List<WifiEntry>();
                var errors = new List<int>();
                int interfaceSize = Marshal.SizeOf<WlanInterface>();
                int networkSize = Marshal.SizeOf<WlanNetwork>();
                for (int i = 0; i < count; i++)
                {
                    var item = Marshal.PtrToStructure<WlanInterface>(IntPtr.Add(interfaces, 8 + i * interfaceSize));
                    var id = item.Id;
                    error = WlanGetAvailableNetworkList(handle, ref id, 0, IntPtr.Zero, out var networks);
                    if (error != 0) { errors.Add((int)error); continue; }
                    try
                    {
                        int networkCount = Marshal.ReadInt32(networks);
                        if (networkCount < 0 || networkCount > 4096) throw new InvalidDataException("Invalid Wi-Fi network count.");
                        for (int j = 0; j < networkCount; j++)
                        {
                            var network = Marshal.PtrToStructure<WlanNetwork>(IntPtr.Add(networks, 8 + j * networkSize));
                            if (network.SsidLength > 32) continue;
                            entries.Add(new WifiEntry(network.Ssid.AsSpan(0, (int)network.SsidLength).ToArray(), network.BssidCount));
                        }
                    }
                    finally { WlanFreeMemory(networks); }
                }
                return new WifiReadResult(entries, errors, count);
            }
            finally { WlanFreeMemory(interfaces); }
        }
        finally { WlanCloseHandle(handle, IntPtr.Zero); }
    }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    private struct WlanInterface
    {
        public Guid Id;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 256)] public string Description;
        public uint State;
    }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    private struct WlanNetwork
    {
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 256)] public string ProfileName;
        public uint SsidLength;
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 32)] public byte[] Ssid;
        public uint BssType, BssidCount, Connectable, Reason, PhyCount;
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 8)] public uint[] PhyTypes;
        public uint MorePhyTypes, Signal, Security, Auth, Cipher, Flags, Reserved;
    }

    [DllImport("wlanapi.dll")]
    private static extern uint WlanOpenHandle(uint version, IntPtr reserved, out uint negotiated, out IntPtr handle);
    [DllImport("wlanapi.dll")]
    private static extern uint WlanEnumInterfaces(IntPtr handle, IntPtr reserved, out IntPtr interfaces);
    [DllImport("wlanapi.dll")]
    private static extern uint WlanGetAvailableNetworkList(IntPtr handle, ref Guid id, uint flags, IntPtr reserved, out IntPtr networks);
    [DllImport("wlanapi.dll")]
    private static extern uint WlanCloseHandle(IntPtr handle, IntPtr reserved);
    [DllImport("wlanapi.dll")]
    private static extern void WlanFreeMemory(IntPtr memory);
}
