namespace GitHubCompanion;

internal static class Program
{
    [STAThread]
    private static void Main(string[] args)
    {
        ApplicationConfiguration.Initialize();
        if (args.Length == 1 && args[0] == "--package-check")
        {
            using var icon = typeof(MainForm).Assembly.GetManifestResourceStream("GitHubCompanion.Assets.CodeCat.ico")
                ?? throw new InvalidOperationException("The Code Cat icon resource is missing.");
            using var decodedIcon = new Icon(icon);
            if (!File.Exists(Path.Combine(AppContext.BaseDirectory, "GitHubCompanion.Hook.exe")))
                throw new InvalidOperationException("The hook helper is missing.");
            using var setup = new NetworkSetupControls(
                () => new WifiResult(Array.Empty<string>(), "Package check"),
                () => Array.Empty<AddressChoice>());
            using var view = new CompanionView(setup);
            view.CreateControl();
            if (view.Tabs.TabPages.Count != 5) throw new InvalidOperationException("The app view could not be initialized.");
            return;
        }
        Application.Run(new MainForm());
    }
}
