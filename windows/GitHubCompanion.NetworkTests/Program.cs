using System.ComponentModel;
using System.Net;
using System.Net.NetworkInformation;
using System.Runtime.InteropServices;
using System.Text;
using GitHubCompanion;

internal static class Program
{
    [STAThread]
    private static void Main(string[] args)
    {
        if (args.Length == 1 && args[0] == "--inspect-personal")
        {
            string helper = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                "Programs", "GitHubCompanion", "GitHubCompanion.Hook.exe");
            var actual = HookRegistration.Inspect(HookRegistration.PersonalDirectory(), helper);
            Console.WriteLine($"Personal registration: {actual.State}; current helper exists: {actual.CurrentHelperExists}");
            return;
        }
        Application.SetHighDpiMode(HighDpiMode.SystemAware);
        SynchronizationContext.SetSynchronizationContext(new WindowsFormsSynchronizationContext());
        var task = RunAsync(args);
        while (!task.IsCompleted)
        {
            Application.DoEvents();
            Thread.Sleep(5);
        }
        task.GetAwaiter().GetResult();
        Console.WriteLine("Network setup checks passed.");
    }

    private static async Task RunAsync(string[] args)
    {
        static void Check(bool condition, string message) { if (!condition) throw new Exception(message); }
        Check(NetworkDiscovery.IsSuitableAddress(IPAddress.Parse("192.168.10.2")), "LAN IPv4 omitted.");
        Check(NetworkDiscovery.IsSuitableAddress(IPAddress.Parse("10.0.0.2")), "Private IPv4 omitted.");
        foreach (var ip in new[] { "0.0.0.0", "127.0.0.2", "169.254.1.1", "224.1.1.1", "255.255.255.255", "::1" })
            Check(!NetworkDiscovery.IsSuitableAddress(IPAddress.Parse(ip)), "Unsuitable IP accepted: " + ip);
        Check(NetworkDiscovery.DecodeSsid(Encoding.UTF8.GetBytes(" Café & Co ")) == " Café & Co ", "SSID bytes were changed.");
        foreach (var bytes in new[] { Array.Empty<byte>(), new byte[] { 0xff }, Encoding.UTF8.GetBytes("a\nb"),
                     Encoding.UTF8.GetBytes("a\u202eb"), new byte[33] })
            Check(NetworkDiscovery.DecodeSsid(bytes) is null, "Unsafe or unsupported SSID accepted.");

        WifiEntry Entry(string name, uint count = 1) => new(Encoding.UTF8.GetBytes(name), count);
        var discovered = NetworkDiscovery.FindNetworks(() => new WifiReadResult(
            new[] { Entry("Same"), Entry("Same"), Entry("same"), Entry("not visible", 0), Entry(""), new WifiEntry(new byte[] { 0xff }, 1) },
            new[] { 5 }, 2));
        Check(discovered.Networks.Count == 2 && discovered.Networks.Contains("Same") && discovered.Networks.Contains("same"),
            "SSID duplicate, visibility or case handling failed.");
        Check(discovered.Status.Contains("Some") && discovered.Status.Contains("Location") && discovered.Status.Contains("omitted"),
            "Partial discovery did not explain omitted SSIDs and access denial.");
        Check(NetworkDiscovery.FindNetworks(() => throw new Win32Exception(5)).Status.Contains("Location"),
            "Access denial did not explain location permissions.");
        Check(NetworkDiscovery.FindNetworks(() => throw new Win32Exception(1062)).Status.Contains("1062"),
            "WLAN service failure was hidden.");
        Check(NetworkDiscovery.FindNetworks(() => new WifiReadResult(Array.Empty<WifiEntry>(), Array.Empty<int>(), 0))
            .Status.Contains("No Wi-Fi adapter"), "Missing adapter was not reported.");

        var networkType = typeof(NetworkDiscovery).GetNestedType("WlanNetwork", System.Reflection.BindingFlags.NonPublic)!;
        var interfaceType = typeof(NetworkDiscovery).GetNestedType("WlanInterface", System.Reflection.BindingFlags.NonPublic)!;
        Check(Marshal.SizeOf(networkType) == 628 && Marshal.OffsetOf(networkType, "SsidLength").ToInt32() == 512 &&
              Marshal.OffsetOf(networkType, "BssidCount").ToInt32() == 552 && Marshal.SizeOf(interfaceType) == 532,
            "Windows WLAN struct layout is incorrect.");

        var addresses = new[] { new AddressChoice(IPAddress.Parse("192.168.1.50"), "Example Ethernet", NetworkInterfaceType.Ethernet),
            new AddressChoice(IPAddress.Parse("10.20.30.40"), "Example VPN", NetworkInterfaceType.Tunnel) };
        using var release = new ManualResetEventSlim();
        bool denied = false;
        using var panel = new NetworkSetupControls(() =>
        {
            release.Wait();
            return denied ? NetworkDiscovery.FindNetworks(() => throw new Win32Exception(5)) :
                new WifiResult(new[] { "Example Wi-Fi", "Guest & Test" }, "Simulated Wi-Fi results.");
        }, () => addresses);
        using var form = new PreviewForm { ClientSize = new Size(420, 470), Text = "Simulated setup preview",
            StartPosition = FormStartPosition.Manual, Location = new Point(-2000, -2000), ShowInTaskbar = false };
        form.Controls.Add(panel);
        panel.Location = new Point(15, 50);
        form.CreateControl();
        panel.CreateControl();
        var boxes = panel.Controls.OfType<ComboBox>().ToArray();
        Check(boxes.Length == 2 && boxes[1].Items.Count == 2, "IPv4 choices were not populated.");
        boxes[0].Text = "manual network";
        boxes[1].Text = "10.1.2.3";
        var refreshing = panel.RefreshAsync();
        boxes[0].Text = "typed during refresh";
        boxes[1].Text = "10.2.3.4";
        release.Set();
        await refreshing;
        Check(panel.Ssid == "typed during refresh" && panel.Address == "10.2.3.4", "Refresh overwrote manual input.");
        boxes[0].SelectedIndex = 0;
        boxes[1].SelectedIndex = 0;
        Check(panel.Ssid == "Example Wi-Fi" && panel.Address == "192.168.1.50", "Selection submitted a label instead of its value.");
        Check(boxes[1].Items[0] is AddressChoice choice && choice.Description.Contains("Example Ethernet"), "Adapter context missing.");
        denied = true;
        await panel.RefreshAsync();
        Check(panel.Ssid == "Example Wi-Fi" && panel.WifiStatus.Contains("Location") && boxes[0].Items.Count == 0,
            "Access failure lost manual input or left stale choices.");
        using var unavailable = new NetworkSetupControls(() => discovered, () => throw new NetworkInformationException(5));
        Check(unavailable.AddressStatus.Contains("manually"), "Address enumeration failure was hidden.");

        if (args.Length != 0)
        {
            denied = false;
            await panel.RefreshAsync();
            boxes[0].SelectedIndex = 0;
            boxes[1].SelectedIndex = 0;
            form.Controls.Add(new Label { Text = "SIMULATED EXAMPLE — no real network data", AutoSize = true, Location = new Point(15, 15) });
            form.Show();
            Application.DoEvents();
            using var image = new Bitmap(form.Width, form.Height);
            form.DrawToBitmap(image, new Rectangle(Point.Empty, image.Size));
            image.Save(args[0], System.Drawing.Imaging.ImageFormat.Png);
        }
        await UiChecks.RunAsync(args.Length > 1 ? args[1] : null);
        HookChecks.Run();
    }

    private sealed class PreviewForm : Form
    {
        protected override bool ShowWithoutActivation => true;
    }
}
