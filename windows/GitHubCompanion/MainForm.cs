using System.IO.Ports;
using System.Net;
using System.Text;
using System.Text.Json;
using System.ComponentModel;

namespace GitHubCompanion;

internal sealed class MainForm : Form
{
    private readonly CompanionView view = new();
    private readonly NotifyIcon tray = new() { Text = "GitHub Companion" };
    private readonly Stream windowIconStream;
    private readonly Stream trayIconStream;
    private readonly Icon windowIcon;
    private readonly Icon trayIcon;
    private readonly Identity identity;
    private readonly DemoServer server;
    private readonly MonitoringState monitor = new();
    private readonly CharacterPreference characterPreference = new(CharacterPreference.DefaultPath);
    private readonly MonitorListener monitorListener;
    private readonly System.Windows.Forms.Timer monitorTimer = new() { Interval = 500 };
    private bool liveMode = true;
    private bool started;
    private CompanionCharacter selectedCharacter;
    private MonitorView? lastView;
    private string? lastRoster;
    private string? lastHistory;
    private string? repositoryHookDirectory;
    private long hookStatusAt;
    private string CurrentHookHelper => Path.Combine(AppContext.BaseDirectory, "GitHubCompanion.Hook.exe");

    public MainForm()
    {
        windowIconStream = typeof(MainForm).Assembly.GetManifestResourceStream("GitHubCompanion.Assets.CodeCat.ico")
            ?? throw new InvalidOperationException("The Code Cat icon resource is missing.");
        trayIconStream = typeof(MainForm).Assembly.GetManifestResourceStream("GitHubCompanion.Assets.CodeCat.ico")
            ?? throw new InvalidOperationException("The Code Cat icon resource is missing.");
        windowIcon = new Icon(windowIconStream);
        trayIcon = new Icon(trayIconStream, SystemInformation.SmallIconSize);
        Icon = windowIcon;
        tray.Icon = trayIcon;
        tray.Visible = true;
        identity = new Identity();
        server = new DemoServer(identity.Certificate, identity.Token, ShowStatus);
        monitorListener = new MonitorListener(monitor, ShowStatus);
        server.Initialize();
        try
        {
            var character = characterPreference.Load();
            view.Character.SelectedIndex = (int)character;
            server.SetCharacter(character);
            selectedCharacter = character;
            view.CharacterStatus.Text = $"Selected: {view.Character.SelectedItem}";
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or InvalidDataException)
        {
            view.CharacterStatus.Text = "Character preference could not be loaded; using Cat: " + ex.Message;
        }
        UpdateMonitoring();
        Text = "GitHub Companion";
        ClientSize = new Size(620, 670);
        MinimumSize = new Size(540, 480);
        Controls.Add(view);
        view.AgentList.SelectedIndexChanged += (_, _) => UpdateSelectedDetail();
        view.LiveRequested += () => { liveMode = true; view.ModeStatus.Text = "Display: LIVE"; lastView = null; lastRoster = null; UpdateMonitoring(); };
        view.DemoRequested += mood => { liveMode = false; view.ModeStatus.Text = "Display: DEMO (live activity hidden on display)"; server.SetSnapshot(mood); };
        view.Character.SelectedIndexChanged += CharacterSelectionChanged;
        view.HooksRequested += ChangeHooks;
        view.SelectRepositoryRequested += SelectRepository;
        view.RefreshPortsRequested += RefreshPorts;
        view.ProvisionRequested += async button => await ProvisionAsync(button);

        RefreshPorts();
        RefreshHookStatuses();
        var trayMenu = new ContextMenuStrip();
        trayMenu.Items.Add("Open", null, (_, _) => { Show(); WindowState = FormWindowState.Normal; Activate(); });
        trayMenu.Items.Add("Exit", null, (_, _) => Close());
        tray.ContextMenuStrip = trayMenu;
        tray.DoubleClick += (_, _) => { Show(); WindowState = FormWindowState.Normal; Activate(); };
        Resize += (_, _) => { if (WindowState == FormWindowState.Minimized) Hide(); };
        Shown += (_, _) =>
        {
            if (started) return;
            started = true;
            _ = server.RunAsync();
            _ = monitorListener.RunAsync();
            monitorTimer.Start();
        };
        monitorTimer.Tick += (_, _) =>
        {
            UpdateMonitoring();
            if (Environment.TickCount64 - hookStatusAt >= 5000) RefreshHookStatuses();
        };
        FormClosed += (_, _) =>
        {
            monitorTimer.Dispose(); monitorListener.Dispose(); tray.Dispose();
            windowIcon.Dispose(); trayIcon.Dispose(); windowIconStream.Dispose(); trayIconStream.Dispose();
            server.Dispose(); identity.Dispose();
        };
    }

    private void CharacterSelectionChanged(object? sender, EventArgs e)
    {
        if (view.Character.SelectedIndex is < 0 or > 3) return;
        var requested = (CompanionCharacter)view.Character.SelectedIndex;
        try
        {
            characterPreference.Save(requested);
            server.SetCharacter(requested);
            selectedCharacter = requested;
            string label = view.Character.SelectedItem!.ToString()!;
            view.CharacterStatus.Text = $"Selected: {label}";
            ShowStatus($"Character set to {label}.");
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            view.Character.SelectedIndexChanged -= CharacterSelectionChanged;
            view.Character.SelectedIndex = (int)selectedCharacter;
            view.CharacterStatus.Text = "Character preference could not be saved: " + ex.Message;
            MessageBox.Show(this, "Character preference could not be saved:\n" + ex.Message,
                "Companion character", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            view.Character.SelectedIndexChanged += CharacterSelectionChanged;
        }
    }

    private void UpdateMonitoring()
    {
        var now = DateTimeOffset.UtcNow.ToUnixTimeMilliseconds();
        var summary = monitor.Snapshot(now);
        var current = summary.View;
        int connections = server.ConnectedClients;
        view.DeviceStatus.Text = !server.IsListening ? (started ? "Device: server unavailable" : "Device: server starting") :
            connections == 0 ? "Device: no authenticated connection" :
            $"Device: {connections} authenticated connection(s)";
        view.LiveStatus.Text = "Live: " + current.Message;
        view.ObservedStatus.Text = summary.CapacityExceeded ? $"Observed: {summary.Working} working, {summary.Input} input (cap: partial)" :
            summary.Entries.Count == 0 ? "Observed: no fresh agents (coverage unknown)" :
            $"Observed: {summary.Working} working, {summary.Input} need input (fresh only)";
        UpdateAgentList(summary, now);
        var history = monitor.History();
        view.UpdateHistory(history);
        string historyKey = JsonSerializer.Serialize(history.Select(entry => new
        {
            entry.Sequence, Age = Math.Clamp((now - entry.ReceivedMs) / 5000, 0, 1_728_000),
        }));
        if (historyKey != lastHistory)
        {
            lastHistory = historyKey;
            server.SetHistory(history, now);
        }
        var lastEvent = monitor.LastAcceptedMs;
        var health = MonitoringHealth.From(lastEvent, now, liveMode);
        view.HealthStatus.Text = $"Hooks: {health.Description}; monitoring coverage unknown";
        server.SetHealth(health);
        view.EventStatus.Text = lastEvent.HasValue
            ? "Live hooks: last event " + DateTimeOffset.FromUnixTimeMilliseconds(lastEvent.Value).ToLocalTime().ToString("T") + " (source unknown)"
            : "Live hooks: waiting; start or resume a supported session";
        if (!liveMode) return;
        string roster = JsonSerializer.Serialize(new
        {
            summary.CapacityExceeded,
            Entries = summary.Entries.Select(entry => new
            {
                entry.Id, entry.Session, entry.Mood, entry.Workspace,
                Age = Math.Max(0, (now - entry.ReceivedMs) / 5000),
            }),
        });
        if (current == lastView && roster == lastRoster) return;
        lastView = current;
        lastRoster = roster;
        var mood = current.Mood switch
        {
            MonitorMood.Working => "busy",
            MonitorMood.InputRequested => "input",
            MonitorMood.TurnFinished => "happy",
            MonitorMood.Idle => "idle",
            MonitorMood.Error => "error",
            _ => "unknown",
        };
        string message = summary.CapacityExceeded ? $"{current.Message}; {summary.Working} work, {summary.Input} input (partial)" :
            summary.Entries.Count == 0 ? current.Message :
            $"{current.Message}; observed {summary.Working} working, {summary.Input} input";
        server.SetSnapshot(mood, message, summary, now);
    }

    private void UpdateAgentList(MonitorSummary summary, long now)
    {
        var agentList = view.AgentList;
        int? selected = agentList.SelectedItems.Count == 0 ? null : (int)agentList.SelectedItems[0].Tag!;
        agentList.BeginUpdate();
        bool sameRows = agentList.Items.Count == summary.Entries.Count;
        if (sameRows)
            for (int i = 0; i < summary.Entries.Count; i++)
                if ((int)agentList.Items[i].Tag! != summary.Entries[i].Id) { sameRows = false; break; }
        if (!sameRows) agentList.Items.Clear();
        for (int i = 0; i < summary.Entries.Count; i++)
        {
            var entry = summary.Entries[i];
            string label = entry.IsSubagent ? $"Subagent {entry.Id}" : $"Session {entry.Session}";
            if (!sameRows)
            {
                var item = new ListViewItem(label) { Tag = entry.Id };
                item.SubItems.Add(entry.Workspace ?? "Unknown");
                item.SubItems.Add(AgentState(entry.Mood));
                item.SubItems.Add($"{Math.Max(0, (now - entry.ReceivedMs) / 1000)}s ago");
                agentList.Items.Add(item);
                if (entry.Id == selected) item.Selected = true;
            }
            else
            {
                agentList.Items[i].Text = label;
                agentList.Items[i].SubItems[1].Text = entry.Workspace ?? "Unknown";
                agentList.Items[i].SubItems[2].Text = AgentState(entry.Mood);
                agentList.Items[i].SubItems[3].Text = $"{Math.Max(0, (now - entry.ReceivedMs) / 1000)}s ago";
            }
        }
        agentList.EndUpdate();
        UpdateSelectedDetail();
    }

    private void UpdateSelectedDetail()
    {
        var agentList = view.AgentList;
        if (agentList.SelectedItems.Count == 0)
        {
            view.DetailStatus.Text = "Select an agent for details.";
            return;
        }
        var item = agentList.SelectedItems[0];
        view.DetailStatus.Text = $"{item.Text}: folder {item.SubItems[1].Text}, {item.SubItems[2].Text}, " +
            $"updated {item.SubItems[3].Text}. Session title and tool details are unavailable.";
    }

    private static string AgentState(MonitorMood mood) => mood switch
    {
        MonitorMood.Working => "Working",
        MonitorMood.InputRequested => "Needs input",
        MonitorMood.TurnFinished => "Turn finished",
        MonitorMood.Idle => "Idle",
        MonitorMood.Error => "Error",
        _ => "Unknown",
    };

    private void SelectRepository()
    {
        using var picker = new FolderBrowserDialog { Description = "Select the repository root" };
        if (picker.ShowDialog(this) != DialogResult.OK) return;
        if (!Directory.Exists(Path.Combine(picker.SelectedPath, ".git")) &&
            !File.Exists(Path.Combine(picker.SelectedPath, ".git")))
        {
            MessageBox.Show(this, "Select a Git repository root.");
            return;
        }
        repositoryHookDirectory = HookRegistration.RepositoryDirectory(picker.SelectedPath);
        RefreshHookStatuses();
    }

    private void RefreshHookStatuses()
    {
        hookStatusAt = Environment.TickCount64;
        view.PersonalHookStatus.Text = DescribeHook("Personal", HookRegistration.Inspect(HookRegistration.PersonalDirectory(), CurrentHookHelper));
        if (repositoryHookDirectory is not null)
            view.RepositoryHookStatus.Text = DescribeHook("Repository", HookRegistration.Inspect(repositoryHookDirectory, CurrentHookHelper)) +
                "\n" + repositoryHookDirectory;
    }

    private static string DescribeHook(string scope, HookInspection info)
    {
        string text = info.State switch
        {
            HookState.NotInstalled => "not installed",
            HookState.Current => "enabled and current",
            HookState.Previous => "recognized previous helper; update available",
            HookState.PreviousHelperMissing => "recognized previous helper is missing; update available",
            HookState.CurrentHelperMissing => "registered helper is missing; reinstall the app",
            HookState.Conflict => "file changed or unrecognized; no automatic changes",
            HookState.Invalid => "invalid file; no automatic changes",
            HookState.RecoveryNeeded => "update interrupted; inspect the preserved backup",
            _ => "unable to inspect: " + info.Detail,
        };
        if (!info.CurrentHelperExists && info.State is not HookState.CurrentHelperMissing)
            text += " (current app helper missing)";
        return $"{scope} hooks: {text}.";
    }

    private void ChangeHooks(bool repository, bool install)
    {
        if (repository && repositoryHookDirectory is null) SelectRepository();
        string? directory = repository ? repositoryHookDirectory : HookRegistration.PersonalDirectory();
        if (directory is null) return;
        var info = HookRegistration.Inspect(directory, CurrentHookHelper);
        string scope = repository ? "Repository" : "Personal";
        if ((install && info.State == HookState.Current) || (!install && info.State == HookState.NotInstalled))
        {
            string message = install ? $"{scope} Companion hooks are already enabled." : $"{scope} Companion hooks are not installed.";
            ShowStatus(message);
            MessageBox.Show(this, message, "Companion hooks");
            RefreshHookStatuses();
            return;
        }
        bool supported = install
            ? info.CurrentHelperExists && info.State is (HookState.NotInstalled or HookState.Previous or HookState.PreviousHelperMissing)
            : info.State is HookState.Current or HookState.CurrentHelperMissing or HookState.Previous or HookState.PreviousHelperMissing;
        if (!supported)
        {
            string message = DescribeHook(scope, info) + "\n\nNo hook files were changed. Inspect the file or reinstall the app as appropriate.";
            ShowStatus(DescribeHook(scope, info));
            MessageBox.Show(this, message, "Companion hooks", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            RefreshHookStatuses();
            return;
        }

        bool update = install && info.State is (HookState.Previous or HookState.PreviousHelperMissing);
        string action = update ? $"Update the recognized Companion registration from:\n{info.RegisteredHelper}\n\nto:\n{CurrentHookHelper}" :
            install ? $"Create the Companion registration using:\n{CurrentHookHelper}" : "Remove the recognized Companion registration";
        string warning = update ? "\n\nIf interrupted, the original may remain as a backup that needs manual recovery." : "";
        if (MessageBox.Show(this, $"{action}\n\nHook file:\n{info.Path}\n\nOnly this matching file will be changed. Other hooks are untouched. " +
                "Prompt text and tool data are not forwarded. Start or resume a supported session afterward." + warning,
            "Confirm hook change", MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes) return;
        try { ShowStatus(install ? HookRegistration.Install(info, CurrentHookHelper) : HookRegistration.Remove(info)); }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or Win32Exception or InvalidOperationException or ArgumentException)
        {
            ShowStatus("Hook change failed: " + ex.Message);
            MessageBox.Show(this, "The hook change could not be completed:\n" + ex.Message, "Companion hooks",
                MessageBoxButtons.OK, MessageBoxIcon.Warning);
        }
        finally { RefreshHookStatuses(); }
    }

    private void RefreshPorts()
    {
        var ports = view.Ports;
        string? selected = ports.SelectedItem as string;
        ports.Items.Clear();
        ports.Items.AddRange(SerialPort.GetPortNames().Order().ToArray());
        if (selected is not null && ports.Items.Contains(selected)) ports.SelectedItem = selected;
        else if (ports.Items.Count == 1) ports.SelectedIndex = 0;
    }

    private async Task ProvisionAsync(Button button)
    {
        if (view.Ports.SelectedItem is not string port || string.IsNullOrWhiteSpace(view.NetworkSetup.Ssid) ||
            Encoding.UTF8.GetByteCount(view.NetworkSetup.Ssid) > 32 || Encoding.UTF8.GetByteCount(view.Password.Text) is < 8 or > 63 ||
            !IPAddress.TryParse(view.NetworkSetup.Address, out var ip) || ip.AddressFamily != System.Net.Sockets.AddressFamily.InterNetwork ||
            IPAddress.IsLoopback(ip) || ip.Equals(IPAddress.Any))
        {
            MessageBox.Show(this, "Choose a serial port, Wi-Fi name, 8-63 byte password, and this PC's LAN IPv4 address.", "Invalid setup");
            return;
        }
        if (MessageBox.Show(this, "Send network and pairing details to the selected device over USB?", "Confirm setup",
                MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes) return;

        button.Enabled = false;
        try
        {
            var payload = JsonSerializer.Serialize(new
            {
                version = 1, ssid = view.NetworkSetup.Ssid, password = view.Password.Text, host = ip.ToString(), port = 37841,
                certificate = identity.Certificate.ExportCertificatePem(), token = identity.Token,
            });
            using var serial = new SerialPort(port, 115200)
                { DtrEnable = false, RtsEnable = false, WriteTimeout = 3000, ReadTimeout = 5000 };
            serial.Open();
            await Task.Delay(1500);
            if (IsDisposed) return;
            serial.DiscardInBuffer();
            serial.WriteLine(payload);
            view.Password.Clear();
            string response = await Task.Run(() =>
            {
                var until = DateTime.UtcNow.AddSeconds(5);
                while (DateTime.UtcNow < until)
                {
                    string line = serial.ReadLine().Trim();
                    if (line == "Companion: setup saved" || line.StartsWith("Companion: invalid setup") ||
                        line == "Companion: setup storage failed") return line;
                }
                throw new TimeoutException("Device did not confirm setup.");
            });
            ShowStatus(response);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or InvalidOperationException or TimeoutException)
        {
            ShowStatus("Setup failed: " + ex.Message);
        }
        finally { if (!button.IsDisposed) button.Enabled = true; }
    }

    private void ShowStatus(string message)
    {
        if (IsDisposed || Disposing || !IsHandleCreated) return;
        if (InvokeRequired)
        {
            try { BeginInvoke(() => ShowStatus(message)); }
            catch (InvalidOperationException) when (IsDisposed || Disposing || !IsHandleCreated) { }
            return;
        }
        view.ActivityStatus.Text = "Activity: " + message;
    }
}
