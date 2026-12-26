// Installer for the Conflict: Desert Storm mod (Steam or GOG version). One exe; the mod's files are inside it (payload.zip).
// It holds no game files: DesertStorm.exe is changed in place (4 bytes) and changed back by Remove.
// Command line, for tests: /install or /remove, /dir "<game>", /reg <key under HKCU to use instead of the real ones>
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;
using Microsoft.Win32;

[assembly: AssemblyTitle("CDS Online Co-op Setup")]
[assembly: AssemblyDescription("Installer of a free, open-source fan mod for Conflict: Desert Storm")]
[assembly: AssemblyProduct("CDS Online Co-op")]
[assembly: AssemblyCompany("CDS Online Co-op (unofficial fan mod)")]
[assembly: AssemblyVersion("0.25.0.0")]
[assembly: AssemblyInformationalVersion("Multi-language test")]

class Problem : Exception { public Problem(string m) : base(m) { } }

static class Mod
{
    const string AppId = "211780", ExeName = "DesertStorm.exe", State = "DesertStormMod", Conf = "dgVoodoo.conf";
    const string FreshExe = "D712F5EC82C14DA66B098332B3CC9C99689091F46317112EA35DFD393DC3E164";
    const string ReadyExe = "5FAD84215F64F9C91727FF95FCC6DA1D7BA923A41FA849138E542C51617ED7A3";
    // section flags: marks the parts of the exe that hold code as code, which current Windows insists on
    static readonly int[] At = { 412, 415, 615, 655 };
    static readonly byte[] Fresh = { 0x40, 0xC0, 0xC0, 0xC0 }, Ready = { 0x60, 0xE0, 0xE0, 0xE0 };
    const string Layers = @"Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers";
    public static string TestReg;     // tests only

    static string Hash(byte[] b) { using (var h = SHA256.Create()) return BitConverter.ToString(h.ComputeHash(b)).Replace("-", ""); }

    // ---- finding the game
    public static string FindGame()
    {
        var steam = new List<string>();
        foreach (var k in new[] { @"HKEY_CURRENT_USER\Software\Valve\Steam|SteamPath", @"HKEY_LOCAL_MACHINE\SOFTWARE\WOW6432Node\Valve\Steam|InstallPath", @"HKEY_LOCAL_MACHINE\SOFTWARE\Valve\Steam|InstallPath" })
        {
            var p = k.Split('|');
            var v = Registry.GetValue(p[0], p[1], null) as string;
            if (!string.IsNullOrEmpty(v)) steam.Add(v.Replace('/', '\\'));
        }
        var libs = new List<string>(steam);
        foreach (var s in steam)
            try
            {
                foreach (Match m in Regex.Matches(File.ReadAllText(Path.Combine(s, @"steamapps\libraryfolders.vdf")), "\"path\"\\s+\"([^\"]+)\""))
                    libs.Add(m.Groups[1].Value.Replace(@"\\", @"\"));
            }
            catch (IOException) { }
            catch (UnauthorizedAccessException) { }
        foreach (var l in libs)
            try
            {
                string name = "conflict_desert_storm", man = Path.Combine(l, @"steamapps\appmanifest_" + AppId + ".acf");
                if (File.Exists(man))
                {
                    var m = Regex.Match(File.ReadAllText(man), "\"installdir\"\\s+\"([^\"]+)\"");
                    if (m.Success) name = m.Groups[1].Value;
                }
                var dir = Path.Combine(l, @"steamapps\common", name);
                if (File.Exists(Path.Combine(dir, ExeName))) return dir;
            }
            catch (IOException) { }
            catch (ArgumentException) { }
        return "";
    }

    static void CheckGame(string dir, bool removing)
    {
        if (string.IsNullOrWhiteSpace(dir) || !File.Exists(Path.Combine(dir, ExeName)))
            throw new Problem("DesertStorm.exe is not in that folder. Choose the folder the game is installed in.");
        foreach (var p in Process.GetProcessesByName("DesertStorm"))
        {
            bool ours = true;
            try { ours = string.Equals(Path.GetDirectoryName(p.MainModule.FileName), dir, StringComparison.OrdinalIgnoreCase); } catch { }
            if (ours) throw new Problem("The game is running. Close it, then try again.");
        }
        if (!removing)
        {
            var exe = File.ReadAllBytes(Path.Combine(dir, ExeName));
            var h = Hash(exe);
            if (h != FreshExe && h != ReadyExe)
                throw new Problem("The setup doesn't know this version of DesertStorm.exe, so nothing was changed.\r\n\r\n" +
                    (OnDisc(exe) ? "This looks like the old version on CD. Its copy protection doesn't run on current Windows, and the mod isn't made for it or tested on it. You need the Steam or GOG version."
                                 : "The mod is for the Steam or GOG version and isn't tested on others. On Steam, right-click the game, choose Properties > Installed Files > Verify integrity, then run this again. On GOG, please send us the log named below, so that we can add your version.") +
                    "\r\n\r\nYou don't need a separate German version to play in German: with the mod you can choose German, French, Spanish, Italian or Polish in the launcher's settings.");
        }
        var probe = Path.Combine(dir, "write-test.tmp");
        try { File.WriteAllText(probe, ""); File.Delete(probe); }
        catch (UnauthorizedAccessException) { throw new Problem("Windows doesn't allow changes in the game's folder. Right-click the setup program, choose Run as administrator, and try again."); }
    }

    // SafeDisc, the copy protection of the versions on CD, leaves this mark in the exe.
    static bool OnDisc(byte[] exe) { return Encoding.GetEncoding(28591).GetString(exe).Contains("BoG_ *90.0&!!"); }

    public static string Describe(byte[] exe)
    {
        var h = Hash(exe); int pe = BitConverter.ToInt32(exe, 60), n = BitConverter.ToUInt16(exe, pe + 6), at = pe + 24 + BitConverter.ToUInt16(exe, pe + 20);
        var parts = Enumerable.Range(0, n).Select(i => Encoding.ASCII.GetString(exe, at + 40 * i, 8).TrimEnd('\0') + " " + BitConverter.ToInt32(exe, at + 40 * i + 16));
        return (h == FreshExe ? "Steam's" : h == ReadyExe ? "Steam's, prepared for the mod" : "UNKNOWN") + ", " + exe.Length + " bytes, SHA-256 " + h + (OnDisc(exe) ? ", CD version with SafeDisc" : "") +
            ", made " + new DateTime(1970, 1, 1).AddSeconds(BitConverter.ToUInt32(exe, pe + 8)).ToString("yyyy-MM-dd") + ", start " + BitConverter.ToInt32(exe, pe + 40).ToString("X") + ", parts: " + string.Join(", ", parts);
    }

    static void SetExe(string dir, bool ready)
    {
        var path = Path.Combine(dir, ExeName);
        var b = File.ReadAllBytes(path);
        var h = Hash(b);
        if (h == (ready ? ReadyExe : FreshExe) || (h != FreshExe && h != ReadyExe)) return;
        for (int i = 0; i < At.Length; i++) b[At[i]] = (ready ? Ready : Fresh)[i];
        if (Hash(b) != (ready ? ReadyExe : FreshExe)) throw new Problem("DesertStorm.exe could not be prepared; it was left as it was.");
        Put(path, b);
    }

    // Written beside the target first, so a full disk or a power cut never leaves half a file.
    static void Put(string path, byte[] b)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(path));
        var tmp = path + ".new";
        File.WriteAllBytes(tmp, b);
        if (File.Exists(path)) { File.SetAttributes(path, FileAttributes.Normal); File.Delete(path); }
        File.Move(tmp, path);
    }

    static Dictionary<string, byte[]> Payload()
    {
        var d = new Dictionary<string, byte[]>(StringComparer.OrdinalIgnoreCase);
        using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream("payload.zip"))
        using (var z = new ZipArchive(s))
            foreach (var e in z.Entries.Where(e => !e.FullName.EndsWith("/")))
                using (var o = e.Open()) using (var m = new MemoryStream()) { o.CopyTo(m); d[e.FullName.Replace('/', '\\')] = m.ToArray(); }
        return d;
    }

    static string ListFile(string dir) { return Path.Combine(dir, State, "installed.txt"); }
    static string Backup(string dir, string f) { return Path.Combine(dir, State, "backup", f); }
    static List<string> Installed(string dir) { return File.Exists(ListFile(dir)) ? File.ReadAllLines(ListFile(dir)).Where(l => l != "").ToList() : new List<string>(); }
    public static bool IsInstalled(string dir) { try { return dir != "" && File.Exists(ListFile(dir)); } catch { return false; } }

    static void DeleteFile(string dir, string f)
    {
        var p = Path.Combine(dir, f);
        if (File.Exists(p)) { File.SetAttributes(p, FileAttributes.Normal); File.Delete(p); }
        for (var d = Path.GetDirectoryName(p); d.Length > dir.Length && Directory.Exists(d) && !Directory.EnumerateFileSystemEntries(d).Any(); d = Path.GetDirectoryName(d))
            Directory.Delete(d);
    }

    // ---- install and remove
    public static string Install(string dir)
    {
        dir = Path.GetFullPath(dir).TrimEnd('\\');
        CheckGame(dir, false);
        var files = Payload();
        var before = Installed(dir);
        bool update = before.Count > 0;
        foreach (var f in files.Keys)      // whatever else is there under our names is put aside first
        {
            var p = Path.Combine(dir, f);
            if (!before.Contains(f, StringComparer.OrdinalIgnoreCase) && File.Exists(p)) Put(Backup(dir, f), File.ReadAllBytes(p));
        }
        Put(ListFile(dir), Lines(before.Union(files.Keys, StringComparer.OrdinalIgnoreCase)));   // before copying: Remove works even if this stops halfway
        foreach (var f in before.Where(f => !files.ContainsKey(f))) DeleteFile(dir, f);
        foreach (var f in files)
        {
            var p = Path.Combine(dir, f.Key);
            if (f.Key == Conf) Put(p, Configure(update && File.Exists(p) ? File.ReadAllBytes(p) : f.Value, update && File.Exists(p)));
            else Put(p, f.Value);
        }
        foreach (var f in files)
            if (f.Key != Conf && Hash(File.ReadAllBytes(Path.Combine(dir, f.Key))) != Hash(f.Value)) throw new Problem("This file was not written correctly: " + f.Key + "\r\nAn antivirus program may have blocked it.");
        SetExe(dir, true);
        Put(ListFile(dir), Lines(files.Keys));
        AddCompat(dir);
        return update ? "Updated. Your settings were kept." : "Installed. Start the game as usual.";
    }

    static byte[] Lines(IEnumerable<string> l) { return Encoding.UTF8.GetBytes(string.Join("\r\n", l) + "\r\n"); }

    public static string Remove(string dir)
    {
        dir = Path.GetFullPath(dir).TrimEnd('\\');
        if (!IsInstalled(dir)) throw new Problem("The mod isn't installed in that folder.");
        CheckGame(dir, true);
        SetExe(dir, false);
        RemoveCompat(dir);
        foreach (var f in Installed(dir))
        {
            DeleteFile(dir, f);
            var b = Backup(dir, f);
            if (File.Exists(b)) { Put(Path.Combine(dir, f), File.ReadAllBytes(b)); DeleteFile(dir, Path.Combine(State, "backup", f)); }
        }
        foreach (var f in new[] { "DesertStormFix.log", @"Mods\DesertStormFix-report.txt", State + @"\compat.txt", State + @"\installed.txt" }) DeleteFile(dir, f);
        return "Removed. The game is back to how it was. Your saved games were not touched.";
    }

    // ---- dgVoodoo's settings: its own file, with our values and this PC's screen size
    static byte[] Configure(byte[] conf, bool screenOnly)
    {
        var text = Encoding.UTF8.GetString(conf);
        var dm = new DEVMODE(); dm.dmSize = (short)Marshal.SizeOf(typeof(DEVMODE));
        string screen = EnumDisplaySettings(null, -1, ref dm) && dm.dmPelsWidth >= 640 ? dm.dmPelsWidth + "x" + dm.dmPelsHeight : "1920x1080";
        var set = new List<string[]> { new[] { "DirectXExt", "ExtraEnumeratedResolutions", screen } };
        if (!screenOnly) set.AddRange(new[] {
            new[] { "General", "FullScreenMode", "false" }, new[] { "General", "ScalingMode", "stretched_ar" }, new[] { "General", "CenterAppWindow", "true" },
            new[] { "GeneralExt", "WindowedAttributes", "borderless, fullscreensize" },
            new[] { "DirectX", "VRAM", "512" }, new[] { "DirectX", "Filtering", "16" }, new[] { "DirectX", "Antialiasing", "4x" },
            new[] { "DirectX", "AppControlledScreenMode", "false" }, new[] { "DirectX", "DisableAltEnterToToggleScreenMode", "false" },
            new[] { "DirectX", "dgVoodooWatermark", "false" },
            new[] { "DirectXExt", "DefaultEnumeratedResolutions", "none" }, new[] { "DirectXExt", "EnumeratedResolutionBitdepths", "32" } });
        foreach (var s in set)
        {
            var r = new Regex(@"(^\[" + s[0] + @"\]\s*$(?:(?!^\[).*$\n?)*?^" + s[1] + @"[ \t]*=)[^\r\n]*", RegexOptions.Multiline);
            if (!r.IsMatch(text)) { if (screenOnly) continue; throw new Problem("dgVoodoo.conf has no " + s[1] + "."); }
            text = r.Replace(text, m => m.Groups[1].Value + " " + s[2], 1);
        }
        return Encoding.UTF8.GetBytes(text);
    }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Ansi)]
    struct DEVMODE
    {
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmDeviceName;
        public short dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra; public int dmFields, x, y, orientation, fixedOutput;
        public short dmColor, dmDuplex, dmYResolution, dmTTOption, dmCollate;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmFormName;
        public short dmLogPixels; public int dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency, a, b, c, d, e, f, g, h;
    }
    [DllImport("user32.dll", CharSet = CharSet.Ansi)] static extern bool EnumDisplaySettings(string dev, int mode, ref DEVMODE dm);

    // ---- Windows settings, all for this user only
    static RegistryKey Key(string path) { return Registry.CurrentUser.CreateSubKey(TestReg == null ? path : TestReg + "\\" + path); }

    static void AddCompat(string dir)     // sharp picture on scaled screens, no "fullscreen optimisations"
    {
        var note = Path.Combine(dir, State, "compat.txt");
        using (var k = Key(Layers))
        {
            var exe = Path.Combine(dir, ExeName);
            var old = k.GetValue(exe) as string ?? "";
            if (!File.Exists(note)) File.WriteAllText(note, old);
            var v = old == "" ? "~" : old;
            foreach (var f in new[] { "DISABLEDXMAXIMIZEDWINDOWEDMODE", "HIGHDPIAWARE" })
                if (!v.Split(' ').Contains(f)) v += " " + f;
            k.SetValue(exe, v);
        }
    }

    static void RemoveCompat(string dir)
    {
        var note = Path.Combine(dir, State, "compat.txt");
        if (!File.Exists(note)) return;
        var old = File.ReadAllText(note);
        using (var k = Key(Layers))
            if (old == "") k.DeleteValue(Path.Combine(dir, ExeName), false); else k.SetValue(Path.Combine(dir, ExeName), old);
    }
}

// What a failed attempt leaves for a bug report: the reason and what the game's folder looks like. It stays on this PC until somebody
// sends it; the Windows user name is taken out.
static class Report
{
    public const string Name = "CDS-setup-log.txt";

    // The message for the player, with where the file is.
    public static string Save(string dir, bool removing, Exception x)
    {
        string text = x is Problem ? x.Message : "It didn't work: " + x.Message, log = Text(dir ?? "", removing, x);
        foreach (var to in new[] { Path.GetDirectoryName(Application.ExecutablePath), Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), Path.GetTempPath() })
            try { var p = Path.Combine(to, Name); File.WriteAllText(p, log); return text + "\r\n\r\nTo report this, send the file " + Name + ". It says what went wrong and is here:\r\n" + p; }
            catch (Exception) { }
        return text;
    }

    static string Text(string dir, bool removing, Exception x)
    {
        var s = new StringBuilder();
        Action<string, Func<string>> add = (n, f) => { string v; try { v = f(); } catch (Exception e) { v = "? (" + e.Message + ")"; } s.Append(n + ": " + v + "\r\n"); };
        Func<string, string> win = n => Convert.ToString(Registry.GetValue(@"HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Windows NT\CurrentVersion", n, ""));
        string exe = Path.Combine(dir, "DesertStorm.exe");
        s.Append("CDS Online Co-op setup log\r\n");
        add("Setup", () => ((AssemblyInformationalVersionAttribute)Assembly.GetExecutingAssembly().GetCustomAttributes(typeof(AssemblyInformationalVersionAttribute), false)[0]).InformationalVersion);
        add("Time", () => DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss"));
        add("Tried to", () => removing ? "remove the mod" : "install the mod");
        s.Append("\r\nREASON\r\n" + (x is Problem ? x.Message : x.ToString()) + "\r\n\r\nTHIS PC\r\n");
        add("Windows", () => (Environment.OSVersion.Version.Build >= 22000 || int.Parse(win("CurrentBuild")) >= 22000 ? win("ProductName").Replace("Windows 10", "Windows 11") : win("ProductName")) + " " + win("DisplayVersion") + ", build " + win("CurrentBuild") + (Environment.Is64BitOperatingSystem ? ", 64 bit" : ", 32 bit"));
        add("Language", () => System.Globalization.CultureInfo.InstalledUICulture.Name + ", region " + System.Globalization.CultureInfo.CurrentCulture.Name);
        add("Run as administrator", () => new System.Security.Principal.WindowsPrincipal(System.Security.Principal.WindowsIdentity.GetCurrent()).IsInRole(System.Security.Principal.WindowsBuiltInRole.Administrator) ? "yes" : "no");
        s.Append("\r\nTHE GAME\r\n");
        add("Folder", () => dir == "" ? "none chosen" : dir);
        add("Folder Steam has it in", () => { var f = Mod.FindGame(); return f == "" ? "not found" : f; });
        add("Free space", () => new DriveInfo(Path.GetPathRoot(Path.GetFullPath(dir))).AvailableFreeSpace / (1 << 20) + " MB");
        add("Mod installed there", () => Mod.IsInstalled(dir) ? "yes" : "no");
        if (dir != "" && File.Exists(exe))
        {
            add("DesertStorm.exe", () => Mod.Describe(File.ReadAllBytes(exe)));
            add("Its version", () => { var v = FileVersionInfo.GetVersionInfo(exe); return v.FileVersion + ", " + v.ProductName + ", " + v.CompanyName + ", " + v.Language; });
        }
        if (dir != "" && Directory.Exists(dir))
        {
            add("Saved games there", () => Directory.GetFiles(dir, "*.sav").Length + " (names left out)");
            s.Append("\r\nFILES IN THE FOLDER\r\n");
            add("Folders", () => string.Join(", ", Directory.GetDirectories(dir).Select(Path.GetFileName)));
            add("Data\\Sound", () => string.Join(", ", new DirectoryInfo(Path.Combine(dir, @"Data\Sound")).GetDirectories().Select(d => d.Name + " " + d.GetFiles().Length + " files, " + d.GetFiles().Sum(f => f.Length) + " bytes")));
            try { foreach (var f in new DirectoryInfo(dir).GetFiles().Where(f => f.Extension.ToLowerInvariant() != ".sav").OrderBy(f => f.Name)) s.Append(f.Length.ToString().PadLeft(10) + "  " + f.LastWriteTime.ToString("yyyy-MM-dd") + "  " + f.Name + "\r\n"); }
            catch (Exception e) { s.Append("? (" + e.Message + ")\r\n"); }
        }
        var t = s.ToString();
        foreach (var name in new[] { Environment.UserName, Path.GetFileName(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile)), Environment.MachineName })
            if (!string.IsNullOrEmpty(name)) t = Regex.Replace(t, @"(?<!\w)" + Regex.Escape(name) + @"(?!\w)", "<name>", RegexOptions.IgnoreCase);
        return t;
    }
}

class Window : Form
{
    readonly TextBox path = new TextBox { Left = 16, Top = 92, Width = 402 };
    readonly Button browse = new Button { Text = "Browse...", Left = 426, Top = 90, Width = 82, Height = 25 };
    readonly Button install = new Button { Text = "Install", Left = 16, Top = 132, Width = 130, Height = 34 };
    readonly Button remove = new Button { Text = "Remove the mod", Left = 156, Top = 132, Width = 130, Height = 34 };
    readonly Label status = new Label { Left = 16, Top = 178, Width = 492, Height = 40 };

    public Window()
    {
        Text = "CDS Online Co-op, Multi-language test - Setup"; ClientSize = new Size(524, 226); Font = new Font("Segoe UI", 9f);
        FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; StartPosition = FormStartPosition.CenterScreen;
        Controls.Add(new Label { Left = 16, Top = 14, Width = 492, Height = 52, Text = "Adds online co-op for two, playable tanks, a vehicle spawner and modern graphics to Conflict: Desert Storm (Steam or GOG version). Unfinished beta, unofficial. You can remove it again here at any time." });
        Controls.Add(new Label { Left = 16, Top = 72, Width = 300, Height = 18, Text = "Game folder:" });
        Controls.AddRange(new Control[] { path, browse, install, remove, status });
        path.TextChanged += (s, e) => Refresh2();
        browse.Click += (s, e) => { using (var d = new FolderBrowserDialog { Description = "Choose the folder with DesertStorm.exe in it", SelectedPath = path.Text }) if (d.ShowDialog(this) == DialogResult.OK) path.Text = d.SelectedPath; };
        install.Click += (s, e) => Do(Mod.Install);
        remove.Click += (s, e) => { if (MessageBox.Show(this, "Remove the mod and put the game back to how it was?", Text, MessageBoxButtons.YesNo) == DialogResult.Yes) Do(Mod.Remove); };
        path.Text = Mod.FindGame();
        Refresh2();
        if (path.Text == "") status.Text = "The game wasn't found by itself. Use Browse to choose its folder.";
        AcceptButton = install;
    }
    void Refresh2()
    {
        bool have = Mod.IsInstalled(path.Text);
        install.Text = have ? "Update / repair" : "Install"; remove.Enabled = have;
        status.Text = have ? "The mod is installed here." : "";
    }
    void Do(Func<string, string> work)
    {
        UseWaitCursor = true; install.Enabled = remove.Enabled = false; status.Text = "Working..."; Update();
        string done = null, bad = null;
        try { done = work(path.Text); }
        catch (Exception x) { bad = Report.Save(path.Text, work == Mod.Remove, x); }
        UseWaitCursor = false; install.Enabled = true; Refresh2();
        status.Text = done ?? "Not finished.";
        MessageBox.Show(this, done ?? bad, Text, MessageBoxButtons.OK, done != null ? MessageBoxIcon.Information : MessageBoxIcon.Warning);
    }
}

static class Program
{
    [STAThread]
    static int Main(string[] a)
    {
        Func<string, string> arg = n => { int i = Array.IndexOf(a, n); return i >= 0 && i + 1 < a.Length ? a[i + 1] : null; };
        if (a.Contains("/install") || a.Contains("/remove"))
        {
            Mod.TestReg = arg("/reg");
            string dir = arg("/dir") ?? Mod.FindGame(), text; int code = 0;
            try { text = a.Contains("/install") ? Mod.Install(dir) : Mod.Remove(dir); }
            catch (Exception x) { text = Report.Save(dir, a.Contains("/remove"), x); code = 1; }
            if (arg("/out") != null) File.WriteAllText(arg("/out"), text);
            return code;
        }
        Application.EnableVisualStyles();
        Application.Run(new Window());
        return 0;
    }
}
