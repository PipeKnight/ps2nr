# The setup kit's quick look into a disc image (scripts\DiscImage.cs), built by the C# compiler that Windows PowerShell 5.1 has, with made-up images in
# every layout. The odd SYSTEM.CNF files are those of tests/boot2_cases.py. No game. Run: powershell -NoProfile -File tests\disc_image.ps1
$ErrorActionPreference = 'Stop'
$test = @'
using System;
using System.IO;
using System.Linq;
using System.Text;

public static class DiscImageTest {
    static int failed;
    static string folder;

    static void Check(bool ok, string what, string more = "") {
        if (!ok) ++failed;
        Console.WriteLine((ok ? "ok   " : "FAIL ") + what + (ok ? "" : ": " + more));
    }

    static void Put(byte[] to, int at, int value) { BitConverter.GetBytes(value).CopyTo(to, at); }

    static int Entry(byte[] directory, int at, string name, int sector, int size) {
        int length = 33 + name.Length + (name.Length % 2 == 0 ? 1 : 0);
        if (at / 2048 != (at + length - 1) / 2048) at = (at / 2048 + 1) * 2048;  // an entry never crosses the border of two sectors
        directory[at] = (byte)length;
        Put(directory, at + 2, sector);
        Put(directory, at + 10, size);
        directory[at + 32] = (byte)name.Length;
        Encoding.ASCII.GetBytes(name).CopyTo(directory, at + 33);
        return at + length;
    }

    // A disc with so many other files before SYSTEM.CNF, in sectors of this size
    static string Image(string config, int size = 2048, int data = 0, int others = 3, string name = "SYSTEM.CNF;1", string file = "disc.iso") {
        byte[] text = Encoding.GetEncoding(28591).GetBytes(config), root = new byte[8 * 2048];
        int end = 0;
        for (int i = 0; i < others; ++i) end = Entry(root, end, "FILE" + i.ToString("0000") + ".DAT;1", 30, 1);
        end = Entry(root, end, name, 27, text.Length);
        var sectors = new byte[30][];
        for (int i = 0; i < sectors.Length; ++i) sectors[i] = new byte[2048];
        Encoding.ASCII.GetBytes("\x01" + "CD001").CopyTo(sectors[16], 0);
        Put(sectors[16], 158, 18);
        Put(sectors[16], 166, end);  // not rounded up to whole sectors, as on some real discs
        for (int i = 0; i < 8; ++i) Array.Copy(root, i * 2048, sectors[18 + i], 0, 2048);
        text.CopyTo(sectors[27], 0);
        string path = Path.Combine(folder, file);
        using (var disc = File.Create(path))
            foreach (byte[] sector in sectors) {
                var raw = new byte[size];
                sector.CopyTo(raw, data);
                disc.Write(raw, 0, size);
            }
        return path;
    }

    static void Odd(string what, string config, bool good) {
        string wrong = DiscImage.Wrong(Image(config.Replace("%s", "SLES_000.00")), "Some Game", "SLES_000.00");
        Check((wrong == null) == good, what + (good ? ": accepted" : ": refused"), wrong ?? "accepted");
    }

    static void Disc() {
        const string plain = "BOOT2 = cdrom0:\\SLES_000.00;1\r\nVER = 1.02\r\nVMODE = PAL\r\n", mark = "\u00ef\u00bb\u00bf";
        foreach (var layout in new[] {new[] {2048, 0}, new[] {2352, 24}, new[] {2352, 16}, new[] {2336, 8}, new[] {2448, 24}, new[] {2448, 16}})
            Check(DiscImage.Wrong(Image(plain, layout[0], layout[1]), "Some Game", "SLES_000.00") == null, "sectors of " + layout[0] + " bytes with the data at " + layout[1]);
        DiscImage disc = DiscImage.Read(Image(plain));
        Check(disc.Problem == null && disc.Program == "SLES_000.00" && disc.Version == "1.02" && disc.Starts == "cdrom0:\\SLES_000.00;1", "program and version are known");
        Check(DiscImage.Read(Image(plain, others: 200)).Program == "SLES_000.00", "SYSTEM.CNF in a later sector of the folder, which does not end with a whole sector");
        Check(DiscImage.Read(Image(plain, name: "system.cnf")).Program == "SLES_000.00", "its name in small letters and without a number");
        Check(DiscImage.Wrong(Image(plain), "Some Game", "SLUS_000.00", "sles_000.00") == null, "one of several editions");
        string wrong = DiscImage.Wrong(Image(plain), "Other Game, USA, SLUS-00000", "SLUS_000.00");
        Check(wrong == "This disc starts cdrom0:\\SLES_000.00;1, version 1.02. Expected Other Game, USA, SLUS-00000.", "another game is named", wrong);

        Odd("no spaces", "BOOT2=cdrom0:\\%s;1\r\n", true);
        Odd("tabs", "BOOT2\t=\tcdrom0:\\%s;1\r\nVER\t= 1.00\r\n", true);
        Odd("lower case", "boot2 = cdrom0:\\%s;1\r\n", true);
        Odd("mixed case", "Boot2 = CDROM0:\\%s;1\n", true);
        Odd("leading space", "  BOOT2 = cdrom0:\\%s;1\r\n", true);
        Odd("leading tab", "\tBOOT2 = cdrom0:\\%s;1\n", true);
        Odd("second line", "VER = 1.00\r\nBOOT2 = cdrom0:\\%s;1\r\n", true);
        Odd("CR alone", "BOOT2 = cdrom0:\\%s;1\rVER = 1.00\rVMODE = NTSC\r", true);
        Odd("CR alone, second line", "VER = 1.00\rBOOT2 = cdrom0:\\%s;1\r", true);
        Odd("byte order mark", mark + "BOOT2 = cdrom0:\\%s;1\r\n", true);
        Odd("byte order mark, lower, tabs", mark + "boot2\t=\tcdrom0:\\%s;1\r\n", true);
        Odd("no version suffix", "BOOT2 = cdrom0:\\%s\r\n", true);
        Odd("trailing spaces", "BOOT2 = cdrom0:\\%s;1   \r\n", true);
        Odd("last line, no line end", "VER = 1.00\nBOOT2 = cdrom0:\\%s;1", true);
        Odd("forward slash", "BOOT2 = cdrom0:/%s;1\r\n", true);
        Odd("no BOOT2 line", "VER = 1.00\r\nBOOT20 = x\r\n", false);
        Odd("empty value", "BOOT2 =\r\nVER = 1.00\r\n", false);
        Odd("wildcard", "BOOT2 = cdrom0:\\*;1\r\n", false);
        Odd("folder", "BOOT2 = cdrom0:\\SUB\\%s;1\r\n", false);
        Odd("a longer name", "BOOT2 = cdrom0:\\%sX;1\r\n", false);

        Says("first PlayStation", Image("BOOT = cdrom:\\SLES_000.00;1\r\n"));
        Says("no SYSTEM.CNF", Image(plain, name: "SYSTEM.CNG;1"));
        string path = Image(plain);
        using (var file = new FileStream(path, FileMode.Open)) file.SetLength(25 * 2048);
        Says("not complete", path);
        Says("compressed", Text("disc.chd", "MComprHD and more"));
        Says("the .bin file beside it", Text("disc.cue", "FILE \"disc.bin\" BINARY"));
        Says("not a PlayStation 2 disc image", Text("disc.iso", ""));
        Says("not a PlayStation 2 disc image", Text("disc.iso", string.Join("", Enumerable.Repeat("no disc ", 20000))));
        Says("cannot be read", Path.Combine(folder, "none.iso"));
        Says("cannot be read", folder);
    }

    static string Text(string name, string text) {
        string path = Path.Combine(folder, name);
        File.WriteAllText(path, text);
        return path;
    }

    static void Says(string words, string path) {
        string wrong = DiscImage.Wrong(path, "Some Game", "SLES_000.00") ?? "accepted";
        Check(wrong.Contains(words), "refused: " + words, wrong);
    }

    public static int Run() {
        folder = Path.Combine(Path.GetTempPath(), "disc image " + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(folder);
        try { Disc(); } finally { Directory.Delete(folder, true); }
        Console.WriteLine("disc image: " + failed + " failed");
        return failed;
    }
}
'@
$folder = Join-Path ([IO.Path]::GetTempPath()) ("disc image " + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory $folder | Out-Null
try {
    $file = Join-Path $folder 'Test.cs'
    [IO.File]::WriteAllText($file, $test)
    Add-Type -Path (Join-Path $PSScriptRoot '..\scripts\DiscImage.cs'), $file -ReferencedAssemblies System, System.Core
} finally {
    Remove-Item -Recurse -LiteralPath $folder
}
if ([DiscImageTest]::Run()) { exit 1 }
