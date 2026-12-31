using System.Net;
using System.Net.NetworkInformation;
using GitHubCompanion;

internal static class UiChecks
{
    internal static async Task RunAsync(string? preview)
    {
        static void Check(bool value, string message) { if (!value) throw new Exception(message); }
        var choices = new[] { new AddressChoice(IPAddress.Parse("192.168.1.50"), "Example Ethernet", NetworkInterfaceType.Ethernet) };
        using var network = new NetworkSetupControls(
            () => new WifiResult(new[] { "Example Wi-Fi" }, "Simulated Wi-Fi results."), () => choices);
        using var view = new CompanionView(network);
        using var form = new PreviewForm { ClientSize = new Size(620, 670), Text = "GitHub Companion — SIMULATED PREVIEW",
            StartPosition = FormStartPosition.Manual, Location = new Point(-2000, -2000), ShowInTaskbar = false };
        form.Controls.Add(view);
        form.Show();
        Application.DoEvents();
        Check(view.Tabs.TabPages.Cast<TabPage>().Select(p => p.Text).SequenceEqual(
            new[] { "Monitoring", "Setup", "Demo", "Enablement", "Appearance" }), "Tabs or ordering are incorrect.");
        Check(view.ModeStatus.Visible && view.DeviceStatus.Visible, "Persistent status indicators are hidden.");
        Check(view.AgentList.AccessibleName == "Observed agents" &&
            view.HealthStatus.AccessibleName == "Monitoring connection health" &&
            view.DeviceWifiStatus.Text.Contains("not reported to Windows") &&
            view.HistoryList.AccessibleName == "Recent observed activity" &&
            view.HistoryList.Columns.Cast<ColumnHeader>().Select(c => c.Text)
                .SequenceEqual(new[] { "Event", "Folder", "Agent", "Observed" }) &&
            view.Ports.AccessibleName == "CYD serial port" &&
            view.Password.UseSystemPasswordChar && view.Tabs.TabStop, "Accessibility or password masking regressed.");
        long observedAt = DateTimeOffset.UtcNow.ToUnixTimeMilliseconds();
        view.UpdateHistory(new[]
        {
            new MonitorHistoryEntry(2, 4, 1, true, "i", "Project", observedAt),
            new MonitorHistoryEntry(1, 1, 1, false, "t", null, observedAt),
        });
        Check(view.HistoryList.Items.Count == 2 &&
            view.HistoryList.Items[0].Text == "Input requested" &&
            view.HistoryList.Items[0].SubItems[1].Text == "Project" &&
            view.HistoryList.Items[0].SubItems[2].Text == "Subagent 4" &&
            view.HistoryList.Items[1].Text == "Turn finished" &&
            view.HistoryList.Items[1].SubItems[1].Text == "Unknown",
            "History view did not display the observed events in order.");
        form.Size = new Size(540, 480);
        Application.DoEvents();
        Check(view.Tabs.Width > 400 && view.Tabs.Height > 200 && view.ModeStatus.Visible && view.DeviceStatus.Visible,
            "The layout is unusable at the minimum window size.");
        form.ClientSize = new Size(620, 670);

        var boxes = network.Controls.OfType<ComboBox>().ToArray();
        view.Tabs.SelectedIndex = 1;
        boxes[0].Text = "manual network";
        boxes[1].Text = "192.168.1.20";
        view.Password.Text = "sample-password";
        await network.RefreshAsync();
        view.Tabs.SelectedIndex = 0;
        view.Tabs.SelectedIndex = 1;
        Check(network.Ssid == "manual network" && network.Address == "192.168.1.20" &&
            view.Password.Text == "sample-password", "Changing tabs or refreshing lost setup inputs.");
        int provision = 0, refresh = 0, live = 0, chooseRepository = 0;
        string? demo = null;
        var hooks = new List<(bool Repository, bool Install)>();
        view.ProvisionRequested += _ => provision++;
        view.RefreshPortsRequested += () => refresh++;
        view.LiveRequested += () => live++;
        view.DemoRequested += mood => demo = mood;
        view.HooksRequested += (repository, install) => hooks.Add((repository, install));
        view.SelectRepositoryRequested += () => chooseRepository++;
        Button Find(string name) => view.Controls.Find(name, true).OfType<Button>().Single();
        Find("refreshPorts").PerformClick();
        Find("provision").PerformClick();
        Check(refresh == 1 && provision == 1, "Setup buttons did not dispatch their actions.");
        view.Tabs.SelectedIndex = 2;
        Find("demo_input").PerformClick();
        Check(demo == "input", "Demo selection did not dispatch its state.");
        Find("live").PerformClick();
        Check(live == 1, "Live monitoring control was not available.");
        view.Tabs.SelectedIndex = 3;
        Find("chooseRepository").PerformClick();
        Check(chooseRepository == 1, "Repository selection was not available.");
        foreach (var name in new[] { "enablePersonal", "removePersonal", "enableRepository", "removeRepository" })
            Find(name).PerformClick();
        Check(hooks.SequenceEqual(new[] { (false, true), (false, false), (true, true), (true, false) }),
            "Hook buttons did not preserve scope and operation.");
        view.Tabs.SelectedIndex = 4;
        Check(view.Character.Visible && view.Character.AccessibleName == "Companion character" &&
            view.Character.Items.Cast<string>().SequenceEqual(new[] { "Cat", "Raccoon", "Yellow Labrador", "Bunny" }) &&
            view.Character.SelectedIndex == 0, "Character selection is not accessible or defaults incorrectly.");
        view.Character.SelectedIndex = 1;
        Check((string)view.Character.SelectedItem! == "Raccoon", "Raccoon selection failed.");
        view.Character.SelectedIndex = 2;
        Check((string)view.Character.SelectedItem! == "Yellow Labrador", "Yellow Labrador selection failed.");
        view.Character.SelectedIndex = 3;
        Check((string)view.Character.SelectedItem! == "Bunny", "Bunny selection failed.");

        if (preview is not null)
        {
            view.ModeStatus.Text = "Display: DEMO (live activity hidden on display)";
            view.DeviceStatus.Text = "Device: 1 authenticated connection (simulated)";
            view.LiveStatus.Text = "Live: Last turn finished (simulated)";
            view.EventStatus.Text = "Live hooks: example event (simulated)";
            view.ObservedStatus.Text = "Observed: 1 working, 0 need input (simulated)";
            view.PersonalHookStatus.Text = "Personal hooks: recognized previous helper; update available (simulated).";
            view.RepositoryHookStatus.Text = "Repository hooks: not installed (simulated).";
            var item = new ListViewItem("Session 1");
            item.SubItems.Add("Example folder"); item.SubItems.Add("Working"); item.SubItems.Add("5s ago");
            view.AgentList.Items.Add(item);
            boxes[0].Text = "Example Wi-Fi";
            boxes[1].Text = "192.168.1.50";
            view.Password.Clear();
            view.Ports.Items.Add("Example COM");
            view.Ports.SelectedIndex = 0;
            using var image = new Bitmap(form.Width * 2, form.Height * 2);
            using var graphics = Graphics.FromImage(image);
            for (int i = 0; i < 4; i++)
            {
                view.Tabs.SelectedIndex = i;
                Application.DoEvents();
                using var capture = new Bitmap(form.Width, form.Height);
                form.DrawToBitmap(capture, new Rectangle(Point.Empty, capture.Size));
                graphics.DrawImageUnscaled(capture, (i % 2) * form.Width, (i / 2) * form.Height);
            }
            image.Save(preview, System.Drawing.Imaging.ImageFormat.Png);
        }
    }

    private sealed class PreviewForm : Form
    {
        protected override bool ShowWithoutActivation => true;
    }
}
