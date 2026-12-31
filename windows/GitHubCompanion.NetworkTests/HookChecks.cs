using GitHubCompanion;

internal static class HookChecks
{
    internal static void Run()
    {
        static void Check(bool condition, string message) { if (!condition) throw new Exception(message); }
        static void MustFail(Action action)
        {
            try { action(); }
            catch (Exception ex) when (ex is IOException or InvalidOperationException or System.ComponentModel.Win32Exception) { return; }
            throw new Exception("Unsafe hook operation unexpectedly succeeded.");
        }

        string root = Path.Combine(Path.GetTempPath(), "GitHubCompanionHookTests-" + Guid.NewGuid().ToString("N"));
        try
        {
            string current = Path.Combine(root, "current", "GitHubCompanion.Hook.exe");
            string previous = Path.Combine(root, "old", "GitHubCompanion.Hook.exe");
            Directory.CreateDirectory(Path.GetDirectoryName(current)!);
            Directory.CreateDirectory(Path.GetDirectoryName(previous)!);
            File.WriteAllText(current, "test helper");
            File.WriteAllText(previous, "test helper");
            string personal = Path.Combine(root, "personal", "hooks");
            string repository = HookRegistration.RepositoryDirectory(Path.Combine(root, "repository"));
            string path = Path.Combine(personal, "github-companion.json");
            var missing = HookRegistration.Inspect(personal, current);
            Check(missing.State == HookState.NotInstalled, "Missing hook was not detected.");
            HookRegistration.Install(missing, current);
            var active = HookRegistration.Inspect(personal, current);
            Check(active.State == HookState.Current, "Created hook was not recognized.");
            var original = File.ReadAllBytes(path);
            Check(HookRegistration.Install(active, current).Contains("already") &&
                File.ReadAllBytes(path).AsSpan().SequenceEqual(original), "Repeated enable changed the current hook.");

            Directory.CreateDirectory(repository);
            var other = Path.Combine(repository, "other.json");
            File.WriteAllText(other, "unrelated");
            File.WriteAllBytes(path, HookRegistration.Build(previous));
            var old = HookRegistration.Inspect(personal, current);
            Check(old.State == HookState.Previous, "Previous helper location was not recognized.");
            HookRegistration.Install(old, current);
            Check(HookRegistration.Inspect(personal, current).State == HookState.Current &&
                !Directory.EnumerateFiles(personal, "*.backup").Any(), "Previous hook migration failed.");
            Check(File.ReadAllText(other) == "unrelated", "Migration altered another scope.");

            File.WriteAllBytes(path, HookRegistration.Build(previous));
            File.Delete(previous);
            old = HookRegistration.Inspect(personal, current);
            Check(old.State == HookState.PreviousHelperMissing, "Missing previous helper was not identified.");
            HookRegistration.Install(old, current);
            Check(HookRegistration.Inspect(personal, current).State == HookState.Current, "Missing old helper blocked migration.");
            File.Delete(current);
            Check(HookRegistration.Inspect(personal, current).State == HookState.CurrentHelperMissing, "Missing current helper was not identified.");
            MustFail(() => HookRegistration.Install(HookRegistration.Inspect(personal, current), current));
            File.WriteAllText(current, "test helper");

            File.WriteAllText(path, "{invalid");
            var invalid = HookRegistration.Inspect(personal, current);
            Check(invalid.State == HookState.Invalid, "Invalid JSON was not identified.");
            MustFail(() => HookRegistration.Remove(invalid));
            File.WriteAllText(path, "{\"other\":true}");
            Check(HookRegistration.Inspect(personal, current).State == HookState.Conflict,
                "Unrecognized valid JSON was not treated as a conflict.");
            File.WriteAllBytes(path, HookRegistration.Build(current).Concat(new byte[] { 10 }).ToArray());
            var modified = HookRegistration.Inspect(personal, current);
            Check(modified.State == HookState.Conflict, "A modified registration was recognized as owned.");
            MustFail(() => HookRegistration.Remove(modified));
            Check(File.ReadAllBytes(path).Length == HookRegistration.Build(current).Length + 1, "A modified file was changed.");

            File.WriteAllBytes(path, HookRegistration.Build(previous));
            old = HookRegistration.Inspect(personal, current);
            File.WriteAllText(path, "changed after confirmation");
            MustFail(() => HookRegistration.Install(old, current));
            MustFail(() => HookRegistration.Remove(old));
            Check(File.ReadAllText(path) == "changed after confirmation", "Concurrent edit was clobbered.");
            File.WriteAllBytes(path, HookRegistration.Build(previous));
            old = HookRegistration.Inspect(personal, current);
            using (var locked = new FileStream(path, FileMode.Open, FileAccess.ReadWrite, FileShare.None))
                MustFail(() => HookRegistration.Install(old, current));
            Check(File.ReadAllBytes(path).AsSpan().SequenceEqual(HookRegistration.Build(previous)), "Locked hook was modified.");

            MustFail(() => HookRegistration.Install(old, current, () => throw new IOException("Simulated interruption.")));
            Check(File.ReadAllBytes(path).AsSpan().SequenceEqual(HookRegistration.Build(previous)) &&
                !Directory.EnumerateFiles(personal, "*.backup").Any(), "Failed publish did not restore the original.");
            MustFail(() => HookRegistration.Install(old, current, () => File.WriteAllText(path, "racing registration")));
            var backups = Directory.GetFiles(personal, "*.backup");
            Check(File.ReadAllText(path) == "racing registration" && backups.Length == 1 &&
                File.ReadAllBytes(backups[0]).AsSpan().SequenceEqual(HookRegistration.Build(previous)) &&
                HookRegistration.Inspect(personal, current).State == HookState.RecoveryNeeded,
                "Concurrent replacement was clobbered or the original was not preserved.");
            File.Delete(path);
            File.Move(backups[0], path);

            File.Delete(path);
            missing = HookRegistration.Inspect(personal, current);
            File.WriteAllText(path, "racing registration");
            MustFail(() => HookRegistration.Install(missing, current));
            Check(File.ReadAllText(path) == "racing registration", "A newly created registration was overwritten.");
            File.WriteAllBytes(path, HookRegistration.Build(previous));
            HookRegistration.Remove(HookRegistration.Inspect(personal, current));
            Check(!File.Exists(path) && File.ReadAllText(other) == "unrelated", "Old registration removal was not scoped.");

            HookRegistration.Install(HookRegistration.Inspect(repository, current), current);
            Check(HookRegistration.Inspect(repository, current).State == HookState.Current &&
                HookRegistration.Inspect(personal, current).State == HookState.NotInstalled, "Repository and personal scopes were mixed.");
            File.WriteAllText(Path.Combine(personal, "github-companion.test.backup"), "preserved");
            Check(HookRegistration.Inspect(personal, current).State == HookState.RecoveryNeeded, "Interrupted migration backup was ignored.");
            MustFail(() => HookRegistration.Install(HookRegistration.Inspect(personal, current), current));
        }
        finally { if (Directory.Exists(root)) Directory.Delete(root, true); }
    }
}
