namespace GitHubCompanion;

internal sealed class CompanionView : UserControl
{
    internal readonly Label ModeStatus = new() { AutoSize = true, Text = "Display: LIVE" };
    internal readonly Label DeviceStatus = new() { AutoSize = true, Text = "Device: server starting" };
    internal readonly Label ActivityStatus = new() { AutoSize = true, Text = "Activity: Starting...", MaximumSize = new Size(480, 0) };
    internal readonly Label LiveStatus = new() { AutoSize = true, Text = "Live: monitoring status unknown", MaximumSize = new Size(480, 0) };
    internal readonly Label HealthStatus = new() { AutoSize = true, Text = "Monitoring coverage: unknown", MaximumSize = new Size(480, 0), AccessibleName = "Monitoring connection health" };
    internal readonly Label DeviceWifiStatus = new() { AutoSize = true, Text = "CYD Wi-Fi: check the device (not reported to Windows)", MaximumSize = new Size(480, 0), AccessibleName = "CYD Wi-Fi status" };
    internal readonly Label EventStatus = new() { AutoSize = true, Text = "Live hooks: waiting for events", MaximumSize = new Size(480, 0) };
    internal readonly Label ObservedStatus = new() { AutoSize = true, Text = "Observed: no fresh agents", MaximumSize = new Size(480, 0) };
    internal readonly Label DetailStatus = new() { AutoSize = true, Text = "Select an agent for details.", MaximumSize = new Size(480, 0) };
    internal readonly Label PersonalHookStatus = new() { AutoSize = true, Text = "Personal hooks: checking...", MaximumSize = new Size(480, 0), AccessibleName = "Personal hook registration status" };
    internal readonly Label RepositoryHookStatus = new() { AutoSize = true, Text = "Repository hooks: choose a repository to check.", MaximumSize = new Size(480, 0), AccessibleName = "Repository hook registration status" };
    internal readonly ListView AgentList = new() { Width = 470, Height = 145, View = View.Details,
        FullRowSelect = true, MultiSelect = false, HideSelection = false, AccessibleName = "Observed agents" };
    internal readonly ListView HistoryList = new() { Width = 470, Height = 160, View = View.Details,
        FullRowSelect = true, MultiSelect = false, HideSelection = false, AccessibleName = "Recent observed activity" };
    internal readonly NetworkSetupControls NetworkSetup;
    internal readonly TextBox Password = new() { PlaceholderText = "Wi-Fi password", UseSystemPasswordChar = true,
        Width = 350, AccessibleName = "Wi-Fi password" };
    internal readonly ComboBox Ports = new() { Width = 350, DropDownStyle = ComboBoxStyle.DropDownList, AccessibleName = "CYD serial port" };
    internal readonly ComboBox Character = new() { Width = 200, DropDownStyle = ComboBoxStyle.DropDownList, AccessibleName = "Companion character" };
    internal readonly Label CharacterStatus = new() { AutoSize = true, MaximumSize = new Size(480, 0), AccessibleName = "Character preference status" };
    internal readonly TabControl Tabs = new() { Dock = DockStyle.Fill, AccessibleName = "Companion sections" };

    internal event Action? LiveRequested;
    internal event Action<string>? DemoRequested;
    internal event Action<bool, bool>? HooksRequested;
    internal event Action? SelectRepositoryRequested;
    internal event Action? RefreshPortsRequested;
    internal event Action<Button>? ProvisionRequested;

    internal CompanionView(NetworkSetupControls? networkSetup = null)
    {
        NetworkSetup = networkSetup ?? new NetworkSetupControls();
        Dock = DockStyle.Fill;
        var header = new FlowLayoutPanel { Dock = DockStyle.Top, AutoSize = true, FlowDirection = FlowDirection.TopDown,
            WrapContents = false, Padding = new Padding(12, 8, 12, 4) };
        var modeRow = new FlowLayoutPanel { AutoSize = true, WrapContents = false };
        modeRow.Controls.Add(ModeStatus);
        var live = Button("Show &live monitoring", "live", () => LiveRequested?.Invoke());
        modeRow.Controls.Add(live);
        header.Controls.Add(modeRow);
        header.Controls.Add(DeviceStatus);

        var footer = new FlowLayoutPanel { Dock = DockStyle.Bottom, AutoSize = true, Padding = new Padding(12, 4, 12, 8) };
        footer.Controls.Add(ActivityStatus);
        Controls.Add(Tabs);
        Controls.Add(footer);
        Controls.Add(header);
        Tabs.BringToFront();

        var monitoring = AddTab("Monitoring");
        monitoring.Controls.Add(Instruction("Live hook events and observed agents are shown here, including when the display is in demo mode."));
        monitoring.Controls.Add(LiveStatus);
        monitoring.Controls.Add(DeviceWifiStatus);
        monitoring.Controls.Add(HealthStatus);
        monitoring.Controls.Add(EventStatus);
        monitoring.Controls.Add(ObservedStatus);
        AgentList.Columns.Add("Agent", 100);
        AgentList.Columns.Add("Folder", 140);
        AgentList.Columns.Add("State", 120);
        AgentList.Columns.Add("Updated", 90);
        monitoring.Controls.Add(AgentList);
        monitoring.Controls.Add(DetailStatus);
        monitoring.Controls.Add(Instruction("Recent observed activity (last 32 events since app start; coverage is incomplete):"));
        HistoryList.Columns.Add("Event", 125);
        HistoryList.Columns.Add("Folder", 120);
        HistoryList.Columns.Add("Agent", 105);
        HistoryList.Columns.Add("Observed", 100);
        monitoring.Controls.Add(HistoryList);
        monitoring.Controls.Add(Instruction("Desktop Project chat coverage is not verified; session titles and tool details are unavailable."));

        var setup = AddTab("Setup");
        setup.Controls.Add(Instruction("Connect the CYD by USB. Choose a reachable Wi-Fi network and this PC's address, then select the serial port. Setup is sent only after confirmation."));
        setup.Controls.Add(NetworkSetup);
        setup.Controls.Add(Instruction("&Wi-Fi password (8–63 UTF-8 bytes)"));
        setup.Controls.Add(Password);
        setup.Controls.Add(Instruction("CYD &serial port"));
        setup.Controls.Add(Ports);
        setup.Controls.Add(Button("&Refresh serial ports", "refreshPorts", () => RefreshPortsRequested?.Invoke()));
        var provision = new Button { Text = "&Send setup to device", Name = "provision", AutoSize = true };
        provision.Click += (_, _) => ProvisionRequested?.Invoke(provision);
        setup.Controls.Add(provision);

        var demo = AddTab("Demo");
        demo.Controls.Add(Instruction("Choose a simulated expression for the CYD. Live activity is not sent to the display until you select Show live monitoring."));
        var demoButtons = new FlowLayoutPanel { AutoSize = true, MaximumSize = new Size(480, 0), WrapContents = true };
        foreach (var (mood, label) in new[] { ("idle", "&Idle"), ("busy", "&Busy"), ("input", "Needs &input"),
                     ("happy", "&Happy"), ("error", "E&rror") })
            demoButtons.Controls.Add(Button(label, "demo_" + mood, () => DemoRequested?.Invoke(mood)));
        demo.Controls.Add(demoButtons);

        var enablement = AddTab("Enablement");
        enablement.Controls.Add(Instruction("Hooks send sanitized events locally. Prompt text, tool input and tool output are not forwarded. Each change requires confirmation."));
        enablement.Controls.Add(Instruction("Personal hooks apply to supported local sessions using your Copilot home:"));
        enablement.Controls.Add(PersonalHookStatus);
        enablement.Controls.Add(Button("Enable personal Copilot hooks", "enablePersonal", () => HooksRequested?.Invoke(false, true)));
        enablement.Controls.Add(Button("Remove personal Companion hooks", "removePersonal", () => HooksRequested?.Invoke(false, false)));
        enablement.Controls.Add(Instruction("Repository hooks apply only to the repository you choose:"));
        enablement.Controls.Add(RepositoryHookStatus);
        enablement.Controls.Add(Button("Choose repository", "chooseRepository", () => SelectRepositoryRequested?.Invoke()));
        enablement.Controls.Add(Button("Enable hooks for a repository", "enableRepository", () => HooksRequested?.Invoke(true, true)));
        enablement.Controls.Add(Button("Remove repository Companion hooks", "removeRepository", () => HooksRequested?.Invoke(true, false)));
        enablement.Controls.Add(Instruction("Coverage varies by environment; Desktop Project chat coverage is not verified."));

        var appearance = AddTab("Appearance");
        appearance.Controls.Add(Instruction("Choose the character displayed on the paired CYD. This does not change monitoring."));
        appearance.Controls.Add(Instruction("Companion character"));
        Character.Items.AddRange(new object[] { "Cat", "Raccoon", "Yellow Labrador", "Bunny" });
        Character.SelectedIndex = 0;
        appearance.Controls.Add(Character);
        appearance.Controls.Add(CharacterStatus);
    }

    internal void UpdateHistory(IReadOnlyList<MonitorHistoryEntry> history)
    {
        if (HistoryList.Items.Count == history.Count &&
            (history.Count == 0 || (long)HistoryList.Items[0].Tag! == history[0].Sequence)) return;
        HistoryList.BeginUpdate();
        HistoryList.Items.Clear();
        foreach (var entry in history)
        {
            var item = new ListViewItem(entry.Label) { Tag = entry.Sequence };
            item.SubItems.Add(entry.Workspace ?? "Unknown");
            item.SubItems.Add(entry.IsSubagent ? $"Subagent {entry.Id}" : $"Session {entry.Session}");
            item.SubItems.Add(DateTimeOffset.FromUnixTimeMilliseconds(entry.ReceivedMs).ToLocalTime().ToString("T"));
            HistoryList.Items.Add(item);
        }
        HistoryList.EndUpdate();
    }

    private FlowLayoutPanel AddTab(string title)
    {
        var page = new TabPage(title) { Name = title, AutoScroll = false };
        var content = new FlowLayoutPanel { Dock = DockStyle.Fill, FlowDirection = FlowDirection.TopDown,
            WrapContents = false, AutoScroll = true, Padding = new Padding(12) };
        page.Controls.Add(content);
        Tabs.TabPages.Add(page);
        return content;
    }

    private static Label Instruction(string text) => new() { Text = text, AutoSize = true, MaximumSize = new Size(480, 0),
        Margin = new Padding(3, 5, 3, 5) };

    private static Button Button(string text, string name, Action onClick)
    {
        var button = new Button { Text = text, Name = name, AutoSize = true };
        button.Click += (_, _) => onClick();
        return button;
    }
}
