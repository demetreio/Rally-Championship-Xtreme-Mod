using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Windows.Forms;

public class SetupForm : Form
{
    private static readonly Color Navy = Color.FromArgb(22, 39, 57);
    private static readonly Color Ink = Color.FromArgb(30, 47, 63);
    private static readonly Color Muted = Color.FromArgb(76, 92, 102);
    private static readonly Color Paper = Color.FromArgb(249, 248, 244);
    private static readonly Color Teal = Color.FromArgb(0, 100, 97);
    private static readonly Color Orange = Color.FromArgb(255, 158, 70);
    private static readonly Color Edge = Color.FromArgb(196, 203, 202);
    private const int W = 658, H = 514;
    private readonly float scale;
    private readonly Label location, state, foot, task, percentage;
    private readonly Panel ready, manage, recovery, working;
    private readonly Button browse, action, close;
    private readonly ProgressBar bar;
    private readonly CheckBox georgia;
    private readonly Label stagePath;
    private readonly BackgroundWorker worker = new BackgroundWorker();
    private readonly ToolTip hint = new ToolTip();
    private string root, mode;
    private bool busy, restoring;

    private sealed class SetupRequest
    {
        public string Folder;
        public bool Restore, Georgia;
    }

    public SetupForm(string initialFolder)
    {
        Text = "Rally Championship Xtreme  |  Graphics mod";
        FormBorderStyle = FormBorderStyle.FixedSingle;
        StartPosition = FormStartPosition.CenterScreen;
        MaximizeBox = false;
        AutoScaleMode = AutoScaleMode.None;
        BackColor = Paper;
        ForeColor = Ink;
        DoubleBuffered = true;
        using (Graphics g = CreateGraphics()) scale = g.DpiX / 96f;
        Size area = Screen.PrimaryScreen.WorkingArea.Size;
        // Keep the entire dialog accessible on compact, high-DPI displays.
        scale = Math.Min(scale, Math.Max(.85f, Math.Min((area.Width - 40f) / W, (area.Height - 58f) / H)));
        ClientSize = new Size(P(W), P(H));
        Font = Face(14, false);
        using (MemoryStream stream = new MemoryStream())
        {
            WriteIconData(stream);
            stream.Position = 0;
            using (Icon icon = new Icon(stream, 32, 32)) Icon = (Icon)icon.Clone();
        }

        Panel header = Block(0, 0, W, 100, Navy);
        header.Paint += PaintHeader;
        Caption(header, "GRAPHICS MOD", 30, 16, 300, 22, 13, true, Orange);
        Caption(header, "Rally Championship Xtreme", 28, 37, 460, 46, 31, true, Color.White);

        Caption(this, "Game folder", 28, 116, 210, 28, 17, true, Ink);
        state = Caption(this, "", 238, 116, 392, 28, 14, true, Teal);
        state.TextAlign = ContentAlignment.MiddleRight;
        Panel box = Block(28, 151, 470, 42, Color.White);
        box.Paint += delegate(object sender, PaintEventArgs e) {
            ControlPaint.DrawBorder(e.Graphics, box.ClientRectangle, Edge, ButtonBorderStyle.Solid);
        };
        location = Caption(box, "", 12, 1, 446, 39, 14, false, Ink);
        location.AutoEllipsis = true;
        location.AccessibleName = "Game folder";
        browse = MakeButton(this, "&Browse\u2026", 508, 151, 122, 42, false);
        browse.Click += Browse;
        AllowDrop = true;
        DragEnter += delegate(object sender, DragEventArgs e) {
            e.Effect = !busy && e.Data.GetDataPresent(DataFormats.FileDrop) ?
                DragDropEffects.Copy : DragDropEffects.None;
        };
        DragDrop += DropGame;

        Rectangle screen = Screen.PrimaryScreen.Bounds;
        string native = screen.Width + " \u00d7 " + screen.Height;
        ready = Block(0, 208, W, 221, Paper);
        ready.Paint += PaintFeatures;
        Feature(0, "Native and 4K display modes",
            "Play at " + native + " or render at 3840 \u00d7 2160 and scale to fit.");
        Feature(1, "Upgraded cars and stages",
            "Sharper car and road textures, denser woodland and 3D grass.");
        Feature(2, "Automatic backup",
            "Reopen this installer to restore your original game files.");

        Panel option = new Panel();
        option.Bounds = Box(28, 165, 602, 48);
        option.BackColor = Color.FromArgb(225, 238, 233);
        ready.Controls.Add(option);
        georgia = new CheckBox();
        georgia.Bounds = Box(13, 4, 216, 40);
        georgia.Text = "Install &Georgian Rally";
        georgia.AccessibleName = "Install Georgian Rally";
        georgia.AccessibleDescription = "Adds one stage in Sabaduri Forest, 6.17 kilometres.";
        georgia.Font = Face(16, true);
        georgia.ForeColor = Teal;
        georgia.Cursor = Cursors.Hand;
        georgia.Checked = false;
        option.Controls.Add(georgia);
        Caption(option, "Adds one stage in Sabaduri Forest (6.17 km).",
            233, 4, 358, 40, 14, false, Ink);

        manage = Block(0, 208, W, 221, Paper);
        Caption(manage, "Choose a display mode", 28, 8, 600, 32, 19, true, Ink);
        PlayButton(28, "Play native", native, "Rally.exe", true);
        PlayButton(336, "Play in 4K", "3840 \u00d7 2160", "Rally4K.exe", false);
        Caption(manage, "4K scales to fit your screen. Ultrawide displays will show side bars.",
            28, 151, 602, 28, 15, false, Muted);
        stagePath = Caption(manage, "Single Stage  >  Georgia  >  Stage 1    \u00b7    Sabaduri Forest",
            28, 179, 602, 30, 15, true, Teal);

        recovery = Block(0, 208, W, 221, Paper);
        Caption(recovery, "Restore your original game files", 28, 23, 602, 36, 21, true, Ink);
        Caption(recovery, "A previous operation did not finish. Restore the backup before installing the graphics mod again.",
            28, 64, 602, 70, 16, false, Muted);

        working = Block(0, 208, W, 221, Paper);
        task = Caption(working, "", 28, 24, 507, 56, 16, true, Ink);
        task.AutoEllipsis = true;
        percentage = Caption(working, "", 535, 24, 95, 56, 17, true, Teal);
        percentage.TextAlign = ContentAlignment.MiddleRight;
        bar = new ProgressBar();
        bar.Bounds = Box(28, 92, 602, 19);
        bar.AccessibleName = "Progress";
        working.Controls.Add(bar);
        Caption(working, "Please keep this window open until the operation finishes.",
            28, 124, 602, 50, 15, false, Muted);

        Block(0, 429, W, 1, Edge);
        Panel footer = Block(0, 430, W, 84, Color.White);
        foot = Caption(footer, "", 28, 12, 297, 60, 14, false, Muted);
        georgia.CheckedChanged += delegate { UpdateFooter(); };
        close = MakeButton(footer, "Close", 333, 20, 98, 44, false);
        close.Click += delegate { Close(); };
        action = MakeButton(footer, "", 443, 20, 187, 44, true);
        action.Click += BeginAction;
        CancelButton = close;
        worker.WorkerReportsProgress = true;
        worker.DoWork += Run;
        worker.ProgressChanged += delegate(object sender, ProgressChangedEventArgs e) {
            SetProgress(e.ProgressPercentage, e.UserState as string);
        };
        worker.RunWorkerCompleted += Finished;
        SelectGame(initialFolder, false);
    }

    private int P(int n) { return (int)Math.Round(n * scale); }
    private Rectangle Box(int x, int y, int w, int h)
    {
        return Rectangle.FromLTRB(P(x), P(y), P(x + w), P(y + h));
    }
    private Font Face(int size, bool bold)
    {
        return new Font("Segoe UI", size * scale, bold ? FontStyle.Bold : FontStyle.Regular, GraphicsUnit.Pixel);
    }
    private Panel Block(int x, int y, int w, int h, Color fill)
    {
        Panel p = new Panel();
        p.Bounds = Box(x, y, w, h);
        p.BackColor = fill;
        Controls.Add(p);
        return p;
    }
    private Label Caption(Control parent, string text, int x, int y, int w, int h, int size, bool bold, Color color)
    {
        Label label = new Label();
        label.Text = text;
        label.UseMnemonic = false;
        label.Bounds = Box(x, y, w, h);
        label.Font = Face(size, bold);
        label.TextAlign = ContentAlignment.MiddleLeft;
        label.ForeColor = color;
        label.BackColor = parent.BackColor;
        parent.Controls.Add(label);
        return label;
    }
    private Button MakeButton(Control parent, string text, int x, int y, int w, int h, bool primary)
    {
        Button b = new Button();
        b.Bounds = Box(x, y, w, h);
        b.Text = text;
        b.FlatStyle = FlatStyle.Flat;
        b.Cursor = Cursors.Hand;
        b.Font = Face(15, true);
        StyleButton(b, primary);
        parent.Controls.Add(b);
        return b;
    }
    private static void StyleButton(Button b, bool primary)
    {
        b.BackColor = primary ? Teal : Color.White;
        b.ForeColor = primary ? Color.White : Ink;
        b.FlatAppearance.BorderColor = primary ? Teal : Edge;
        b.FlatAppearance.MouseOverBackColor = primary ? Color.FromArgb(0, 82, 81) : Color.FromArgb(235, 242, 240);
        b.FlatAppearance.MouseDownBackColor = primary ? Navy : Color.FromArgb(217, 232, 229);
    }
    private void Feature(int index, string title, string detail)
    {
        int y = 1 + index * 53;
        Caption(ready, title, 86, y, 544, 23, 16, true, Ink);
        Caption(ready, detail, 86, y + 23, 544, 23, 15, false, Muted);
    }
    private void PlayButton(int x, string title, string subtitle, string exe, bool primary)
    {
        Button b = MakeButton(manage, title + Environment.NewLine + subtitle, x, 54, 294, 90, primary);
        b.Font = Face(17, true);
        b.Click += delegate {
            try
            {
                ProcessStartInfo info = new ProcessStartInfo(Path.Combine(root, exe));
                info.WorkingDirectory = root;
                info.UseShellExecute = false;
                Process.Start(info);
            }
            catch (Exception ex) { Error("Unable to start the game", ex.Message); }
        };
    }
    private void Browse(object sender, EventArgs e)
    {
        using (OpenFileDialog dialog = new OpenFileDialog())
        {
            dialog.Title = "Select the game's Rally.exe";
            dialog.Filter = "Rally Championship Xtreme (Rally.exe)|Rally.exe";
            dialog.RestoreDirectory = true;
            if (Directory.Exists(root)) dialog.InitialDirectory = root;
            if (dialog.ShowDialog(this) == DialogResult.OK) SelectGame(dialog.FileName, true);
        }
    }
    private void DropGame(object sender, DragEventArgs e)
    {
        if (busy) return;
        string[] paths = e.Data.GetData(DataFormats.FileDrop) as string[];
        if (paths == null || paths.Length != 1)
            Error("Choose a game folder", "Drop one Rally.exe or one game folder here.");
        else SelectGame(paths[0], true);
    }
    private void UpdateFooter()
    {
        if (busy) return;
        foot.Text = mode == "installed" ? "Original files backed up." :
            mode == "interrupted" ? "Backup available." :
            (georgia.Checked ? "2.2" : "2.1") + " GB of free space required.";
    }
    private void SelectGame(string path, bool report)
    {
        bool installedGeorgia = false;
        try
        {
            string folder = String.IsNullOrWhiteSpace(path) ? "" : Path.GetFullPath(path);
            if (File.Exists(folder) && String.Equals(Path.GetFileName(folder), "Rally.exe", StringComparison.OrdinalIgnoreCase))
                folder = Path.GetDirectoryName(folder);
            string next = folder.Length == 0 ? "missing" : ModEngine.Mode(folder);
            if (next == "missing" && report)
            {
                Error("Game not found", "Select Rally.exe in your Rally Championship Xtreme game folder.");
                return;
            }
            installedGeorgia = next == "installed" && ModEngine.HasGeorgia(folder);
            if (next != "ready" || !String.Equals(root, folder, StringComparison.OrdinalIgnoreCase))
                georgia.Checked = false;
            root = folder;
            mode = next;
        }
        catch (Exception ex)
        {
            if (report) { Error("Unable to read the game folder", ex.Message); return; }
            mode = "missing";
            root = "";
            Error("Unable to read the game folder", ex.Message);
        }
        bool missing = mode == "missing", installed = mode == "installed", interrupted = mode == "interrupted";
        location.Text = missing ? "Drop Rally.exe here or browse to your game folder" : root;
        location.ForeColor = missing ? Muted : Ink;
        hint.SetToolTip(location, missing ? "" : root);
        state.Text = missing ? "" : installed ? "Mod installed" : interrupted ? "Recovery needed" : "Game found";
        state.ForeColor = interrupted ? Color.FromArgb(160, 74, 10) : Teal;
        ready.Visible = !installed && !interrupted;
        georgia.Enabled = mode == "ready";
        stagePath.Visible = installedGeorgia;
        manage.Visible = installed;
        recovery.Visible = interrupted;
        working.Visible = false;
        browse.Enabled = close.Enabled = action.Visible = true;
        action.Enabled = !missing;
        action.Text = installed || interrupted ? "&Restore original\u2026" : "&Install mod";
        StyleButton(action, !installed && !missing);
        StyleButton(browse, missing);
        UpdateFooter();
        AcceptButton = missing ? browse : mode == "ready" ? action : null;
    }
    private void BeginAction(object sender, EventArgs e)
    {
        if (busy || mode == "missing") return;
        restoring = mode == "installed" || mode == "interrupted";
        if (restoring && MessageBox.Show(this,
            "Restore the original game files from the automatic backup and remove the graphics mod?" +
            Environment.NewLine + Environment.NewLine + root, "Restore original game",
            MessageBoxButtons.YesNo, MessageBoxIcon.Question, MessageBoxDefaultButton.Button2) != DialogResult.Yes) return;
        SetupRequest request = new SetupRequest {
            Folder = root, Restore = restoring, Georgia = !restoring && georgia.Checked
        };
        busy = true;
        AcceptButton = null;
        browse.Enabled = close.Enabled = action.Visible = false;
        ready.Visible = manage.Visible = recovery.Visible = false;
        working.Visible = true;
        state.Text = restoring ? "Restoring original files" : "Installing graphics mod";
        state.ForeColor = Teal;
        foot.Text = "";
        SetProgress(0, "Checking the game folder\u2026");
        worker.RunWorkerAsync(request);
    }
    private static void Run(object sender, DoWorkEventArgs e)
    {
        SetupRequest request = (SetupRequest)e.Argument;
        BackgroundWorker background = (BackgroundWorker)sender;
        ModEngine engine = new ModEngine(request.Folder, delegate(int value, string message) {
            background.ReportProgress(value, message);
        });
        if (request.Restore) engine.Restore();
        else engine.Install(request.Georgia);
    }
    private void SetProgress(int value, string message)
    {
        bar.Value = Math.Max(0, Math.Min(100, value));
        percentage.Text = bar.Value + "%";
        task.Text = message;
        hint.SetToolTip(task, message);
    }
    private void Finished(object sender, RunWorkerCompletedEventArgs e)
    {
        busy = false;
        SelectGame(root, false);
        if (e.Error != null) Error(restoring ? "Restore failed" : "Installation failed", e.Error.Message);
        else if (restoring) state.Text = "Original files restored";
        else if (mode == "installed") foot.Text = "Installation complete. Backup saved.";
    }
    private void Error(string title, string message)
    {
        MessageBox.Show(this, message, title, MessageBoxButtons.OK, MessageBoxIcon.Warning);
    }
    protected override void OnFormClosing(FormClosingEventArgs e)
    {
        base.OnFormClosing(e);
        if (busy) e.Cancel = true;
    }
    protected override void Dispose(bool disposing)
    {
        if (disposing) { hint.Dispose(); worker.Dispose(); }
        base.Dispose(disposing);
    }

    private void PaintHeader(object sender, PaintEventArgs e)
    {
        Graphics g = e.Graphics;
        g.SmoothingMode = SmoothingMode.AntiAlias;
        g.ScaleTransform(scale, scale);
        g.TranslateTransform(558, 0);
        using (Matrix skew = new Matrix(1, 0, -.38f, 1, 0, 0)) g.MultiplyTransform(skew);
        using (Brush tile = new SolidBrush(Color.FromArgb(50, 71, 89)))
        using (Brush accent = new SolidBrush(Orange))
        {
            for (int row = 0; row < 4; row++)
                for (int col = row % 2; col < 7; col += 2)
                    g.FillRectangle(tile, col * 25, row * 25, 25, 25);
            g.FillRectangle(accent, -17, -1, 9, 102);
            g.FillRectangle(accent, -25, -1, 3, 102);
        }
    }
    private void PaintFeatures(object sender, PaintEventArgs e)
    {
        Graphics g = e.Graphics;
        g.SmoothingMode = SmoothingMode.AntiAlias;
        g.ScaleTransform(scale, scale);
        g.TranslateTransform(28, 3);
        using (Brush circle = new SolidBrush(Color.FromArgb(225, 238, 233)))
        using (Pen pen = new Pen(Teal, 1.8f))
        {
            pen.LineJoin = LineJoin.Round;
            pen.StartCap = pen.EndCap = LineCap.Round;
            for (int i = 0; i < 3; i++) g.FillEllipse(circle, 0, 53 * i, 44, 44);
            g.DrawRectangle(pen, 11, 13, 22, 15);
            g.DrawLine(pen, 22, 28, 22, 32);
            g.DrawLine(pen, 17, 32, 27, 32);
            g.TranslateTransform(0, 53);
            g.DrawLines(pen, new Point[] { new Point(9, 30), new Point(18, 14), new Point(28, 30), new Point(9, 30) });
            g.DrawLines(pen, new Point[] { new Point(22, 20), new Point(26, 13), new Point(35, 30), new Point(28, 30) });
            g.TranslateTransform(0, 53);
            g.DrawArc(pen, 12, 12, 20, 20, 219, 291);
            g.DrawLines(pen, new Point[] { new Point(9, 21), new Point(12, 16), new Point(17, 19) });
            g.DrawLines(pen, new Point[] { new Point(22, 17), new Point(22, 23), new Point(26, 25) });
        }
    }

    public static void WriteIcon(string fileName)
    {
        using (FileStream file = File.Create(fileName)) WriteIconData(file);
    }
    private static void WriteIconData(Stream stream)
    {
        // Uncompressed BGRA frames work with the .NET Framework resource compiler.
        int[] sizes = { 16, 24, 32, 48, 64 };
        BinaryWriter w = new BinaryWriter(stream);
        w.Write((short)0); w.Write((short)1); w.Write((short)sizes.Length);
        int offset = 6 + 16 * sizes.Length;
        foreach (int size in sizes)
        {
            int length = 40 + size * (size * 4 + ((size + 31) / 32) * 4);
            w.Write((byte)size); w.Write((byte)size); w.Write((short)0);
            w.Write((short)1); w.Write((short)32); w.Write(length); w.Write(offset);
            offset += length;
        }
        foreach (int size in sizes)
        {
            w.Write(40); w.Write(size); w.Write(size * 2); w.Write((short)1); w.Write((short)32);
            w.Write(new byte[24]);
            using (Bitmap frame = new Bitmap(size, size))
            {
                using (Graphics g = Graphics.FromImage(frame))
                using (Brush background = new SolidBrush(Navy))
                using (Brush stripe = new SolidBrush(Orange))
                using (GraphicsPath path = new GraphicsPath())
                {
                    g.SmoothingMode = SmoothingMode.AntiAlias;
                    g.ScaleTransform(size / 64f, size / 64f);
                    path.AddArc(0, 0, 22, 22, 180, 90);
                    path.AddArc(42, 0, 22, 22, 270, 90);
                    path.AddArc(42, 42, 22, 22, 0, 90);
                    path.AddArc(0, 42, 22, 22, 90, 90);
                    path.CloseFigure();
                    g.FillPath(background, path);
                    g.TranslateTransform(24, 14);
                    using (Matrix skew = new Matrix(1, 0, -.25f, 1, 0, 0)) g.MultiplyTransform(skew);
                    g.FillRectangle(stripe, -8, 0, 6, 36);
                    for (int y = 0; y < 4; y++)
                        for (int x = y % 2; x < 4; x += 2)
                            g.FillRectangle(Brushes.White, x * 9, y * 9, 9, 9);
                }
                for (int y = size - 1; y >= 0; y--)
                    for (int x = 0; x < size; x++) w.Write(frame.GetPixel(x, y).ToArgb());
                w.Write(new byte[size * ((size + 31) / 32) * 4]);
            }
        }
        w.Flush();
    }
}
