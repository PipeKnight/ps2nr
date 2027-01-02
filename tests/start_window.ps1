# The start window of the setup kit (scripts\StartWindow.cs), built by the C# compiler that Windows PowerShell 5.1 has, and really opened: a timer
# operates it while it is shown. No game. Run: powershell -NoProfile -File tests\start_window.ps1   (prints "start window: 0 failed")
$ErrorActionPreference = 'Stop'
$test = @'
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Windows.Forms;

public static class StartWindowTest {
    static int failed;
    static readonly Encoding bytes = Encoding.GetEncoding(28591);

    static void Check(bool ok, string what, string more = "") {
        if (!ok) ++failed;
        Console.WriteLine((ok ? "ok   " : "FAIL ") + what + (ok ? "" : ": " + more));
    }

    const string Known = "setting\tfullscreen\tDisplay\ndefault\toff\nchoice\toff\tWindow\nchoice\ton\tFull screen\n" +
        "setting\tpicture_format\tPicture format\ndefault\t4:3\nolder\twidescreen\ton\t16:9\nchoice\t4:3\tAs the game shows it\n" +
        "choice\t16:9\t16:9: the whole picture fills a wide screen\nchoice\twide\tWide camera: shows more, nothing is stretched\n" +
        "setting\tscale\tResolution\nunset\tThe game's own choice\nchoice\t1\t1x, as on the PS2: the fastest\nchoice\t2\t2x\n" +
        "setting\tvsync\tVSync\nunset\tAutomatic\nchoice\ton\tOn: no tearing\nchoice\toff\tOff: less delay, but the picture may tear\n";

    static StartWindow New(string folder) {
        var window = new StartWindow("Some Game Recomp", "Your Some Game disc image (Europe, SLES-00000), .iso or .bin",
            "Everything else is in the menu under F1 while you play, such as the keys and the look of the picture.",
            image => image.EndsWith("wrong.iso") ? "This is another game." : null,
            new StartWindow.Setting("controls", "Controls", "Controller or keyboard", "Steering wheel and pedals|--controls wheel")) {Kinds = "*.iso;*.bin"};
        window.Add(Known);
        window.Load(Path.Combine(folder, "start.txt"), Path.Combine(folder, "keys.ini"));
        return window;
    }

    [DllImport("kernel32.dll")] static extern uint SetThreadExecutionState(uint state);

    // Does Windows list this program among those that keep the screen awake? null: only an administrator may ask.
    static bool? KeepsAwake() {
        var question = new ProcessStartInfo("powercfg.exe", "/requests") {UseShellExecute = false, RedirectStandardOutput = true, CreateNoWindow = true};
        using (Process asked = Process.Start(question)) {
            string text = asked.StandardOutput.ReadToEnd();
            asked.WaitForExit();
            int from = text.IndexOf("DISPLAY:"), to = text.IndexOf("SYSTEM:");
            if (asked.ExitCode != 0 || from < 0 || to < from) return null;
            return text.Substring(from, to - from).IndexOf(Path.GetFileName(Process.GetCurrentProcess().MainModule.FileName), StringComparison.OrdinalIgnoreCase) >= 0;
        }
    }

    static T Get<T>(Form form, string name) where T : Control { return (T)form.Controls.Find(name, true).Single(); }

    // Shows the window and lets `act` operate it. A window that is still open then is closed by its Quit button.
    static bool Show(StartWindow window, ref string image, Action<Form> act) {
        Exception fault = null;
        using (var timer = new Timer {Interval = 100}) {
            timer.Tick += (s, e) => {
                if (Application.OpenForms.Count == 0) return;
                timer.Stop();
                Form form = Application.OpenForms[0];
                try { act(form); } catch (Exception wrong) { fault = wrong; }
                if (form.Visible && form.DialogResult == DialogResult.None) Get<Button>(form, "quit").PerformClick();
            };
            timer.Start();
            bool started = window.Show(ref image);
            if (fault != null) throw fault;
            return started;
        }
    }

    static string Chosen(Form form, string name) { return (string)Get<ComboBox>(form, name).SelectedItem; }
    static void Choose(Form form, string name, string begin) {
        var box = Get<ComboBox>(form, name);
        box.SelectedItem = box.Items.Cast<string>().First(text => text.StartsWith(begin));
    }

    static void FirstStart(string folder) {
        string keys = Path.Combine(folder, "keys.ini"), good = Path.Combine(folder, "my game.iso"), wrong = Path.Combine(folder, "wrong.iso"), image = "";
        File.WriteAllText(good, "");
        File.WriteAllText(wrong, "");
        StartWindow window = New(folder);
        bool started = Show(window, ref image, form => {
            Check(Chosen(form, "fullscreen") == "Window" && Chosen(form, "picture_format") == "As the game shows it" && Chosen(form, "scale") == "The game's own choice" && Chosen(form, "vsync") == "Automatic",
                  "nothing chosen yet: what the game does then");
            bool? awake = KeepsAwake();
            if (awake == null) Console.WriteLine("note: no administrator, so nothing is known about the screen's sleep");
            else {
                Check(awake == false, "the screen may sleep while the start window waits");
                SetThreadExecutionState(0x80000002);  // held on purpose
                Check(KeepsAwake() == true, "and this test would see it");
                SetThreadExecutionState(0x80000000);
            }
            Choose(form, "scale", "2x");
            Choose(form, "controls", "Steering");
            var start = Get<Button>(form, "start");
            var path = Get<TextBox>(form, "image");
            var state = Get<Label>(form, "state");
            start.PerformClick();
            Check(form.Visible && state.Text == "Please choose your disc image first.", "no start without a disc image", state.Text);
            path.Text = Path.Combine(folder, "none.iso");
            Check(state.Text == "", "the message goes when the path changes", state.Text);
            start.PerformClick();
            Check(form.Visible && state.Text.StartsWith("There is no such file: "), "nor with a file that is not there", state.Text);
            path.Text = wrong;
            start.PerformClick();
            Check(form.Visible && state.Text == "This is another game.", "nor with another disc", state.Text);
            path.Text = "\"" + good + "\"";  // as Explorer copies a path
            start.PerformClick();
        });
        Check(started && image == good, "the right one starts", image);
        Check(window.Arguments().SequenceEqual(new[] {"--controls", "wheel"}), "only the start program's own settings are options", string.Join(" ", window.Arguments()));
        string problem = window.Save(Path.Combine(folder, "start.txt"), keys);
        Check(problem == null && File.ReadAllText(keys) == "# written by the app before the first start\nscale = 2\n", "only what was changed is written", problem ?? File.ReadAllText(keys));
        Show(New(folder), ref image, form => Check(Chosen(form, "scale") == "2x" && Chosen(form, "controls") == "Steering wheel and pedals" && Get<ComboBox>(form, "scale").Items.Count == 2,
             "the next start shows both", Chosen(form, "scale")));
        image = good;
        Check(!Show(New(folder), ref image, form => Get<Button>(form, "quit").PerformClick()) && image == good, "Quit starts nothing and changes nothing");
        string known = wrong;
        Show(New(folder), ref known, form => Check(Get<Label>(form, "state").Text == "This is another game.", "an image from before that does not fit: the window says why", Get<Label>(form, "state").Text));
        window.Always = false;
        window.Save(Path.Combine(folder, "start.txt"), keys);
        Check(!New(folder).Always, "the window can be switched off");
    }

    static void AfterPlaying(string folder) {
        string keys = Path.Combine(folder, "keys.ini"), image = "";
        // as a player leaves it: comments, another program's line ends, a letter that is no UTF-8, two lines for one thing
        string before = "# Tasten f\u00fcr alles\r\n# scale = 3\r\nCross = Space\r\nscale = 1\nScale = 6\r\n Widescreen = on\r\nVSYNC=0   # mine\n\nshow_speed = on";
        File.WriteAllBytes(keys, bytes.GetBytes(before));
        StartWindow window = New(folder);
        Show(window, ref image, form => {
            Check(Chosen(form, "picture_format").StartsWith("16:9") && Chosen(form, "vsync").StartsWith("Off"), "what F1 wrote, and the older line", Chosen(form, "picture_format") + " / " + Chosen(form, "vsync"));
            Check(Chosen(form, "scale") == "As set in the game: 6", "a value that only F1 offers stays", Chosen(form, "scale"));
        });
        window.Save(Path.Combine(folder, "start.txt"), keys);
        Check(bytes.GetString(File.ReadAllBytes(keys)) == before, "without a change the file stays as it is, byte for byte");
        Show(window, ref image, form => {
            Choose(form, "picture_format", "Wide");
            Choose(form, "scale", "1x");
            Choose(form, "fullscreen", "Full");
            File.WriteAllText(Path.Combine(folder, "a.iso"), "");
            Get<TextBox>(form, "image").Text = Path.Combine(folder, "a.iso");
            Get<Button>(form, "start").PerformClick();
        });
        window.Save(Path.Combine(folder, "start.txt"), keys);
        string wanted = before.Replace("Scale = 6", "scale = 1").Replace(" Widescreen = on", "widescreen = off") + "\nfullscreen = on\npicture_format = wide\n", now = bytes.GetString(File.ReadAllBytes(keys));
        Check(now == wanted, "three changes, and every other byte as before", now);
        File.WriteAllText(keys, "picture_format = wide\nwidescreen = on\n");
        Show(New(folder), ref image, form => Check(Chosen(form, "picture_format").StartsWith("16:9"), "two lines that disagree: the older one was changed later, as in the game"));
        File.SetAttributes(keys, FileAttributes.ReadOnly);
        window = New(folder);
        Show(window, ref image, form => { Choose(form, "vsync", "On"); Get<TextBox>(form, "image").Text = Path.Combine(folder, "a.iso"); Get<Button>(form, "start").PerformClick(); });
        string problem = window.Save(Path.Combine(folder, "start.txt"), keys);
        File.SetAttributes(keys, FileAttributes.Normal);
        Check(problem != null && problem.StartsWith("The settings could not be kept: ") && !File.Exists(keys + ".new"), "a file that cannot be written is said, and nothing is left behind", problem ?? "nothing said");
    }

    // The texts that do not fit into their places when those have only so much of their width
    static List<string> Unfit(Form form, int percent) {
        var all = new List<string>();
        foreach (Control one in form.Controls) {
            int width = one.Width * percent / 100;
            if (one is ComboBox) all.AddRange(((ComboBox)one).Items.Cast<string>().Where(text => TextRenderer.MeasureText(text, one.Font).Width > width - SystemInformation.VerticalScrollBarWidth - 6));
            else if (!(one is TextBox) && one.Text.Length > 0) {
                Size need = one.GetPreferredSize(new Size(one is Label ? width : 0, 0));
                // Windows adds a few pixels above and below the letters; a line that is missing would be 15
                if (need.Width > width || (one is Label && need.Height > one.Height + 5)) all.Add(one.Text);
            }
        }
        return all;
    }

    static void Layout(string folder) {
        string image = "";
        Show(New(folder), ref image, form => {
            Check(form.AcceptButton == Get<Button>(form, "start") && form.CancelButton == Get<Button>(form, "quit"), "Enter starts and Escape quits");
            var all = form.Controls.Cast<Control>().ToList();
            foreach (Control one in all) {
                Check(form.ClientRectangle.Contains(one.Bounds), one.GetType().Name + " " + one.Name + " is inside the window", one.Bounds + " in " + form.ClientRectangle);
                Control over = all.Skip(all.IndexOf(one) + 1).FirstOrDefault(other => one.Bounds.IntersectsWith(other.Bounds));
                Check(over == null, "  and nothing lies over it", over == null ? "" : over.Name + " " + over.Text);
            }
            Check(Unfit(form, 100).Count == 0, "every text fits into its place", string.Join(" | ", Unfit(form, 100)));
            Check(Unfit(form, 40).Any(text => text.StartsWith("Wide camera")) && Unfit(form, 40).Any(text => text.StartsWith("Everything else")), "and this test would notice one that does not", string.Join(" | ", Unfit(form, 40)));
            var order = new List<string>();
            form.ActiveControl = Get<TextBox>(form, "image");
            do {
                order.Add(form.ActiveControl.Name);
                form.SelectNextControl(form.ActiveControl, true, true, true, true);
            } while (form.ActiveControl.Name != "image" && order.Count < 20);
            Check(string.Join(" ", order) == "image browse fullscreen picture_format scale vsync controls always start quit", "the Tab key comes past everything, from top to bottom", string.Join(" ", order));
            Check(all.Where(one => one is ComboBox || one is TextBox).All(one => one.AccessibleName.Length > 0), "a screen reader can name every field");
        });
        // a game with more to say: the window grows with it
        string words = string.Join(" ", Enumerable.Repeat("The wide camera shows more of the road at the sides.", 9));
        var window = new StartWindow("Some Game Recomp", "Your disc image", words, one => null);
        window.Add(Known);
        window.Load(Path.Combine(folder, "start.txt"), Path.Combine(folder, "keys.ini"));
        Show(window, ref image, form => Check(Unfit(form, 100).Count == 0 && Get<Button>(form, "start").Top >= Get<Label>(form, "hint").Bottom && form.ClientRectangle.Contains(Get<Button>(form, "start").Bounds),
             "a long hint is shown whole, above the buttons", string.Join(" | ", Unfit(form, 100)) + " " + Get<Label>(form, "hint").Bounds));
    }

    public static int Run() {
        foreach (var part in new Action<string>[] {FirstStart, AfterPlaying, Layout}) {
            string folder = Path.Combine(Path.GetTempPath(), "start window " + Guid.NewGuid().ToString("N"));
            Directory.CreateDirectory(folder);
            try { part(folder); } finally { Directory.Delete(folder, true); }
        }
        Console.WriteLine("start window: " + failed + " failed");
        return failed;
    }
}
'@
$folder = Join-Path ([IO.Path]::GetTempPath()) ("start window " + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory $folder | Out-Null
try {
    $file = Join-Path $folder 'Test.cs'
    [IO.File]::WriteAllText($file, $test)
    Add-Type -Path (Join-Path $PSScriptRoot '..\scripts\StartWindow.cs'), $file -ReferencedAssemblies System, System.Core, System.Drawing, System.Windows.Forms
} finally {
    Remove-Item -Recurse -LiteralPath $folder
}
if ([StartWindowTest]::Run()) { exit 1 }
