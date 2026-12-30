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
    private const int W = 740, H = 658, BodyHeight = H - 191 - 79;
    private const string ProjectUrl = "https://github.com/demetreio/Rally-Championship-Xtreme-Mod";
    private readonly float scale;
    private readonly Label location, state, foot, task, percentage;
    private readonly Panel ready, manage, recovery, working;
    private readonly Button browse, action, close, controlsButton;
    private readonly ProgressBar bar;
    private readonly CheckBox georgia,cars,stages,trees,controls,fourK,impreza,mustang;
    private readonly Button gameButton,uhdButton;
    private readonly Label advice,selection,scaleHint;
    private bool classic,cd;
    private readonly Label stagePath;
    private readonly BackgroundWorker worker = new BackgroundWorker();
    private readonly ToolTip hint = new ToolTip();
    private string root, mode;
    private bool busy, restoring;

    private sealed class SetupRequest
    {
        public string Folder;
        public bool Restore;
        public Parts Choices;
    }

    public SetupForm(string initialFolder)
    {
        Text = "Rally Championship Xtreme  |  Mod installer";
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

        Panel header = Block(0, 0, W, 94, Navy);
        header.Paint += PaintHeader;
        Caption(header, "MOD INSTALLER    /    3.5.2", 29, 13, 420, 22, 13, true, Orange);
        Caption(header, "Rally Championship Xtreme", 27, 31, 515, 48, 32, true, Color.White);

        Caption(this, "Game folder", 28, 106, 170, 28, 16, true, Ink);
        state = Caption(this, "", 200, 106, 512, 28, 14, true, Teal);
        state.TextAlign = ContentAlignment.MiddleRight;
        Panel box = Block(28, 141, 550, 40, Color.White);
        box.Paint += delegate(object sender, PaintEventArgs e) {
            ControlPaint.DrawBorder(e.Graphics, box.ClientRectangle, Edge, ButtonBorderStyle.Solid);
        };
        location = Caption(box, "", 12, 1, 526, 38, 14, false, Ink);
        location.AutoEllipsis = true;
        location.AccessibleName = "Game folder";
        browse = MakeButton(this, "&Browse\u2026", 590, 141, 122, 40, false);
        browse.Click += Browse;
        AllowDrop = true;
        DragEnter += delegate(object sender, DragEventArgs e) {
            e.Effect = !busy && e.Data.GetDataPresent(DataFormats.FileDrop) ?
                DragDropEffects.Copy : DragDropEffects.None;
        };
        DragDrop += DropGame;

        ready = Block(0, 191, W, BodyHeight, Paper);
        Caption(ready, "Choose your upgrades", 27, 5, 490, 34, 21, true, Ink);
        Button reset=MakeButton(ready,"Reset choices",578,5,134,34,false);
        reset.Click+=delegate { Defaults(); };
        Caption(ready,"Always included   /   Display setup, centered menus, corrected HUD and automatic backup",
                28,39,684,24,14,false,Muted);
        fourK=Option(0, "4K launcher", "Render at 3840 \u00d7 2160 and scale to fit your screen.");
        cars=Option(1, "HD car textures", "Upgrade the bodywork, detailing and finish across the car collection.");
        stages=Option(2, "Stage scenery", "Upgrade roads, grass and distant scenery on the 24 original stages.");
        trees=Option(3, "Solid tree trunks", "Add collisions to the extra trees on the original stages.");
        controls=Option(4, "Xbox and keyboard", "Use analog steering and triggers, then set your own driving controls.");
        georgia=Option(5, "Georgian Rally", "Add Sabaduri Forest (6.17 km) and Turtle Lake Uphill (2.56 km).");
        impreza=Option(6, "2004 Subaru Impreza WRX STI", "Add a 320 bhp, six-speed rally car with all-wheel drive to the WRC class.");
        mustang=Option(7, "1965 Ford Mustang Fastback GT", "Add a 271 bhp V8 with four gears and rear-wheel drive to the Classic class.");
        foreach (CheckBox check in new[]{fourK,cars,stages,trees,controls,georgia,impreza,mustang})
            check.CheckedChanged+=delegate { UpdateFooter(); };
        advice=Caption(ready,"",28,351,684,35,13,true,Teal);

        manage = Block(0,191,W,BodyHeight,Paper);
        Caption(manage,"Ready to race",27,6,470,36,22,true,Ink);
        controlsButton = MakeButton(manage,"&Controls\u2026",568,5,144,38,false);
        controlsButton.Click += delegate {
            try { Program.EditControls(root, this); }
            catch (Exception ex) { Error("Unable to open controls", ex.Message); }
        };
        gameButton=PlayButton(28,"Play","Rally.exe",true);
        uhdButton=PlayButton(376,"Play in 4K"+Environment.NewLine+"3840 \u00d7 2160","Rally4K.exe",false);
        scaleHint=Caption(manage,"",28,154,684,25,14,false,Muted);
        Panel summary=Block(28,186,684,192,Color.White,manage);
        Caption(summary,"INSTALLED UPGRADES",16,10,610,23,13,true,Teal);
        selection=Caption(summary,"",16,34,650,74,16,true,Ink);
        stagePath=Caption(summary,"",16,108,650,46,14,false,Ink);
        Caption(summary,"To change upgrades, restore your original files and run setup again.",16,156,650,25,14,false,Muted);

        recovery = Block(0,191,W,BodyHeight,Paper);
        Caption(recovery,"Restore your original game files",28,38,684,34,21,true,Ink);
        Caption(recovery,"A previous operation did not finish. Close the game and restore the backup before installing again.",
            28,80,675,65,16,false,Muted);
        working = Block(0,191,W,BodyHeight,Paper);
        task = Caption(working,"",28,54,568,58,18,true,Ink);
        task.AutoEllipsis = true;
        percentage = Caption(working,"",604,54,108,58,22,true,Teal);
        percentage.TextAlign = ContentAlignment.MiddleRight;
        bar = new ProgressBar();
        bar.Bounds = Box(28,126,684,22);
        bar.AccessibleName = "Progress";
        working.Controls.Add(bar);
        Caption(working,"Keep this window open. Setup verifies your files before applying changes.",
            28,164,674,52,15,false,Muted);

        Block(0,H-79,W,1,Edge);
        Panel footer=Block(0,H-78,W,78,Color.White);
        foot=Caption(footer,"",28,9,355,60,14,false,Muted);
        close=MakeButton(footer,"Close",396,17,110,44,false);
        close.Click+=delegate { Close(); };
        action=MakeButton(footer,"",518,17,194,44,true);
        action.Click += BeginAction;
        // Keep Browse first in the tab order. The link stays available
        // in every setup view and opens the browser only on activation.
        header.TabIndex = Controls.Count;
        var project = new LinkLabel {
            Text = "View on GitHub", Bounds = Box(437, 10, 146, 27),
            TextAlign = ContentAlignment.MiddleRight, Font = Face(14, true),
            BackColor = Navy, LinkColor = Color.White, ActiveLinkColor = Orange,
            VisitedLinkColor = Color.White, LinkBehavior = LinkBehavior.AlwaysUnderline,
            AccessibleDescription = ProjectUrl, TabStop = true
        };
        hint.SetToolTip(project, ProjectUrl);
        project.LinkClicked += delegate {
            try { Process.Start(new ProcessStartInfo(ProjectUrl) { UseShellExecute = true }); }
            catch (Exception) { Error("Unable to open GitHub", "Open this address in your browser.\n\n" + ProjectUrl); }
        };
        header.Controls.Add(project);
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
    private Panel Block(int x, int y, int w, int h, Color fill, Control parent=null)
    {
        Panel p = new Panel();
        p.Bounds = Box(x, y, w, h);
        p.BackColor = fill;
        (parent??this).Controls.Add(p);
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
    private CheckBox Option(int index,string title,string detail)
    {
        Panel row=Block(28+348*(index%2),67+72*(index/2),336,67,Color.White,ready);
        CheckBox check=new CheckBox { Text=title, Font=Face(16,true), ForeColor=Ink,
            Cursor=Cursors.Hand, Bounds=Box(14,2,311,24), AccessibleDescription=detail };
        row.Controls.Add(check);
        var label=Caption(row,detail,33,25,293,42,14,false,Muted);
        label.Cursor=Cursors.Hand;
        label.Click+=delegate { if(check.Enabled)check.Checked=!check.Checked; };
        check.EnabledChanged+=delegate {label.ForeColor=check.Enabled?Muted:Color.Gray;};
        check.CheckedChanged+=delegate {
            row.BackColor=check.Checked?Color.FromArgb(224,241,235):Color.White;
            label.BackColor=row.BackColor;
            check.ForeColor=check.Checked?Teal:Ink;
        };
        return check;
    }
    private void Defaults()
    {
        Parts defaults=Parts.Recommended;
        stages.Checked=defaults.HasFlag(Parts.Stages);
        cars.Checked=defaults.HasFlag(Parts.Cars);
        fourK.Checked=defaults.HasFlag(Parts.FourK);
        trees.Checked=defaults.HasFlag(Parts.Trees);
        controls.Checked=defaults.HasFlag(Parts.Controls);
        georgia.Checked=defaults.HasFlag(Parts.Georgia);
        impreza.Checked=defaults.HasFlag(Parts.Impreza);
        mustang.Checked=defaults.HasFlag(Parts.Mustang);
        UpdateFooter();
    }
    private Parts Selected()
    {
        return (cars.Checked?Parts.Cars:0) | (stages.Checked?Parts.Stages:0) |
            (stages.Checked && trees.Checked?Parts.Trees:0) | (fourK.Checked?Parts.FourK:0) |
            (controls.Checked?Parts.Controls:0) | (georgia.Checked?Parts.Georgia:0) |
            (impreza.Checked?Parts.Impreza:0) | (mustang.Checked?Parts.Mustang:0);
    }
    private Button PlayButton(int x,string title,string exe,bool primary)
    {
        Button b=MakeButton(manage,title,x,60,336,86,primary);
        b.Font=Face(17,true);
        b.Click+=delegate {
            try {
                ProcessStartInfo info=new ProcessStartInfo(Path.Combine(root,exe));
                info.WorkingDirectory=root;
                info.UseShellExecute=false;
                Process.Start(info);
            } catch(Exception ex){Error("Unable to start the game",ex.Message);}
        };
        return b;
    }
    private void Summary()
    {
        Size resolution;
        Parts p=ModEngine.Installed(root,out resolution);
        bool ultrawide=resolution.Height>0 && resolution.Width>=2L*resolution.Height;
        bool uhd=p.HasFlag(Parts.FourK);
        bool hasControls=p.HasFlag(Parts.Controls) && Program.SupportsControls(root);
        controlsButton.Visible=controlsButton.Enabled=hasControls;
        gameButton.Width=P(uhd?336:684);
        gameButton.Text=ultrawide?"Play ultrawide":"Play";
        if(!resolution.IsEmpty)
            gameButton.Text+=Environment.NewLine+resolution.Width+" \u00d7 "+resolution.Height;
        uhdButton.Visible=uhd;
        scaleHint.Text=uhd?"4K uses a 16:9 picture with side bars on ultrawide displays.":
            "The game uses the resolution saved in its display settings.";
        var installed=new System.Collections.Generic.List<string>{"Display and HUD"};
        if(uhd)installed.Add("4K");
        if(p.HasFlag(Parts.Cars))installed.Add("HD cars");
        if(p.HasFlag(Parts.Stages))installed.Add("Stage scenery");
        if(p.HasFlag(Parts.Trees))installed.Add("Solid trunks");
        if(hasControls)installed.Add("Xbox and keyboard");
        if(p.HasFlag(Parts.Georgia))installed.Add("Georgian Rally");
        if(p.HasFlag(Parts.Impreza))installed.Add("2004 Impreza WRX STI");
        if(p.HasFlag(Parts.Mustang))installed.Add("1965 Mustang Fastback GT");
        selection.Text=String.Join("   \u00b7   ",installed);
        stagePath.Text=p.HasFlag(Parts.Georgia)?
            File.Exists(Path.Combine(root,@"Data\Levels\turtlelk2.rcx"))?
            "Single Stage  >  Georgia  >  1  Sabaduri Forest   /   2  Turtle Lake Uphill":
            "Single Stage  >  Georgia  >  Stage 1     /     Sabaduri Forest":
            "Your original rally schedule and stage selection are unchanged.";
        if((p&(Parts.Impreza|Parts.Mustang))!=0){
            var entries=new System.Collections.Generic.List<string>();
            if(p.HasFlag(Parts.Impreza))entries.Add("WRC  >  Impreza STI '04");
            if(p.HasFlag(Parts.Mustang))entries.Add("Classic  >  Mustang GT '65");
            string entry=String.Join("     /     ",entries)+"     /     Separate saves and replays";
            stagePath.Text=p.HasFlag(Parts.Georgia)?stagePath.Text+Environment.NewLine+entry:entry;
        }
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
        if(busy)return;
        if(mode=="ready"){
            if(!stages.Checked)trees.Checked=false;
            trees.Enabled=stages.Checked;
            bool added=impreza.Checked || mustang.Checked;
            advice.Text=added?(impreza.Checked && mustang.Checked?"30 cars":"29 cars")+
                "   /   This selection uses separate copies of your saves, profiles, records and replays.":
                !stages.Checked?"Select Stage scenery to enable solid tree trunks on the original stages.":
                cd?"No CD needed after setup. Your original files will be backed up automatically.":
                "You can restore your original game at any time. Saves and player profiles stay in place.";
            foot.Text=Options.Space(Selected())+" of free space required"+
                (added?Environment.NewLine+"Allow extra space for your player data.":"");
        }else if(mode=="installed")foot.Text="Original files backed up.";
        else if(mode=="interrupted")foot.Text="Backup available.";
        else foot.Text="Select the extracted game to continue.";
    }
    private void SelectGame(string path,bool report)
    {
        string issue=null;
        try{
            string folder=String.IsNullOrWhiteSpace(path)?"":Path.GetFullPath(path);
            if(File.Exists(folder) && String.Equals(Path.GetFileName(folder),"Rally.exe",StringComparison.OrdinalIgnoreCase))
                folder=Path.GetDirectoryName(folder);
            string next=folder.Length==0?"missing":ModEngine.Mode(folder);
            if(next=="missing" && report){
                Error("Game not found","Select Rally.exe in your extracted game folder.");
                return;
            }
            root=folder;mode=next;classic=cd=false;
            if(next=="ready"){
                issue=ModEngine.Inspect(root,out classic,out cd);
                if(issue!=null)mode="incompatible";
            }
            if(next=="installed")Summary();
        }catch(Exception ex){
            mode="incompatible";
            issue=ex.Message;
        }
        bool missing=mode=="missing", installed=mode=="installed", interrupted=mode=="interrupted";
        bool valid=mode=="ready";
        location.Text=missing?"Browse to Rally.exe or drop the extracted game folder here":root;
        location.ForeColor=missing?Muted:Ink;
        hint.SetToolTip(location,missing?"":root);
        state.Text=missing?"No game found":installed?"Mod installed":interrupted?"Recovery needed":
            !valid?"Check this folder":cd?"Game found   /   Original CD edition":
            classic?"Game found   /   Original edition":"Game found   /   Updated edition";
        state.ForeColor=interrupted || !valid && !installed?Color.FromArgb(160,74,10):Teal;
        ready.Visible=!installed && !interrupted;
        foreach(Control item in ready.Controls)if(item!=advice)item.Enabled=valid;
        advice.ForeColor=valid?Teal:Color.FromArgb(160,74,10);
        controls.Enabled=georgia.Enabled=impreza.Enabled=mustang.Enabled=valid;
        if(valid)Defaults();
        else if(!installed && !interrupted)
            advice.Text=issue??"Place setup beside Rally.exe and the Data folder, or click Browse to select the game.";
        manage.Visible=installed;
        recovery.Visible=interrupted;
        working.Visible=false;
        browse.Enabled=close.Enabled=action.Visible=true;
        action.Enabled=valid || installed || interrupted;
        action.Text=installed || interrupted?"&Restore original\u2026":"&Install mod";
        StyleButton(action,valid);
        StyleButton(browse,!action.Enabled);
        UpdateFooter();
        AcceptButton=!action.Enabled?browse:valid?action:null;
    }
    private void BeginAction(object sender, EventArgs e)
    {
        if (busy || !action.Enabled) return;
        restoring = mode == "installed" || mode == "interrupted";
        if (restoring && MessageBox.Show(this,
            "Restore the original game files from the automatic backup and remove the selected upgrades?" +
            Environment.NewLine + Environment.NewLine + root, "Restore original game",
            MessageBoxButtons.YesNo, MessageBoxIcon.Question, MessageBoxDefaultButton.Button2) != DialogResult.Yes) return;
        SetupRequest request = new SetupRequest {
            Folder = root, Restore = restoring, Choices = restoring ? Parts.Core : Selected()
        };
        busy = true;
        AcceptButton = null;
        browse.Enabled = close.Enabled = action.Visible = false;
        ready.Visible = manage.Visible = recovery.Visible = false;
        working.Visible = true;
        state.Text = restoring ? "Restoring original files" : "Installing upgrades";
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
        else engine.Install(request.Choices);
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
        g.TranslateTransform(631, 0);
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
