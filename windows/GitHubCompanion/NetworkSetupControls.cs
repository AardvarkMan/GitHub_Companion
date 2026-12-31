using System.Net.NetworkInformation;
using System.Runtime.InteropServices;

namespace GitHubCompanion;

internal sealed class NetworkSetupControls : FlowLayoutPanel
{
    private readonly ComboBox ssid = new() { Width = 350, DropDownStyle = ComboBoxStyle.DropDown, AccessibleName = "Wi-Fi network" };
    private readonly ComboBox address = new() { Width = 350, DropDownStyle = ComboBoxStyle.DropDown, DrawMode = DrawMode.OwnerDrawFixed, AccessibleName = "PC IPv4 address" };
    private readonly Label wifiStatus = new() { AutoSize = true, MaximumSize = new Size(365, 0) };
    private readonly Label addressStatus = new() { AutoSize = true, MaximumSize = new Size(365, 0) };
    private readonly Button refresh = new() { Text = "Refresh networks and IP addresses", AutoSize = true };
    private readonly Func<WifiResult> findNetworks;
    private readonly Func<IReadOnlyList<AddressChoice>> findAddresses;

    internal string Ssid => ssid.Text;
    internal string Address => address.Text;
    internal string WifiStatus => wifiStatus.Text;
    internal string AddressStatus => addressStatus.Text;

    internal NetworkSetupControls(Func<WifiResult>? findNetworks = null,
        Func<IReadOnlyList<AddressChoice>>? findAddresses = null)
    {
        this.findNetworks = findNetworks ?? (() => NetworkDiscovery.FindNetworks());
        this.findAddresses = findAddresses ?? NetworkDiscovery.FindAddresses;
        AutoSize = true;
        FlowDirection = FlowDirection.TopDown;
        WrapContents = false;
        Margin = Padding.Empty;
        Controls.Add(new Label { Text = "Wi-Fi &network (select or enter manually)", AutoSize = true });
        Controls.Add(ssid);
        Controls.Add(new Label { AutoSize = true, MaximumSize = new Size(365, 0),
            Text = "PC results may differ from CYD coverage. Refresh may request Windows location access." });
        wifiStatus.Text = "Select Refresh to list this PC's available networks.";
        Controls.Add(wifiStatus);
        Controls.Add(new Label { Text = "This PC's IPv4 &address (select or enter manually)", AutoSize = true });
        Controls.Add(address);
        addressStatus.Text = "Addresses may include VPN or virtual adapters; device reachability is not guaranteed.";
        Controls.Add(addressStatus);
        address.DropDownWidth = 510;
        address.DrawItem += DrawAddress;
        refresh.Click += async (_, _) => await RefreshAsync();
        Controls.Add(refresh);
        RefreshAddresses();
    }

    internal async Task RefreshAsync()
    {
        refresh.Enabled = false;
        wifiStatus.Text = "Reading this PC's Wi-Fi network list...";
        RefreshAddresses();
        try
        {
            var result = await Task.Run(findNetworks);
            if (IsDisposed) return;
            ReplaceItems(ssid, result.Networks.Cast<object>());
            wifiStatus.Text = result.Status;
        }
        catch (Exception ex) when (ex is InvalidDataException or DllNotFoundException or EntryPointNotFoundException or ExternalException)
        {
            if (IsDisposed) return;
            ReplaceItems(ssid, Array.Empty<object>());
            wifiStatus.Text = "Wi-Fi discovery failed. Check the Wi-Fi adapter and Windows location permissions, or enter the SSID manually.";
        }
        finally { if (!IsDisposed) refresh.Enabled = true; }
    }

    private void RefreshAddresses()
    {
        try
        {
            var choices = findAddresses();
            ReplaceItems(address, choices.Cast<object>());
            addressStatus.Text = choices.Count == 0
                ? "No suitable active IPv4 addresses found. Enter one manually."
                : "Addresses may include VPN or virtual adapters; device reachability is not guaranteed.";
        }
        catch (NetworkInformationException ex)
        {
            ReplaceItems(address, Array.Empty<object>());
            addressStatus.Text = $"Could not read local addresses (Windows error {ex.NativeErrorCode}). Enter an IPv4 address manually.";
        }
    }

    private static void ReplaceItems(ComboBox control, IEnumerable<object> items)
    {
        string text = control.Text;
        control.BeginUpdate();
        try
        {
            control.Items.Clear();
            control.Items.AddRange(items.ToArray());
            control.Text = text;
        }
        finally { control.EndUpdate(); }
    }

    private void DrawAddress(object? sender, DrawItemEventArgs e)
    {
        e.DrawBackground();
        if (e.Index >= 0 && address.Items[e.Index] is AddressChoice item)
        {
            string text = (e.State & DrawItemState.ComboBoxEdit) != 0 ? item.ToString() : item.Description;
            TextRenderer.DrawText(e.Graphics, text, e.Font, e.Bounds, e.ForeColor,
                TextFormatFlags.Left | TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix);
        }
        e.DrawFocusRectangle();
    }
}
