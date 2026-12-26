using System;
using System.Collections.Generic;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Windows.Forms;

// A modal editor. The game reads the resulting INI on its next launch.
public sealed class ControlsForm : Form, IMessageFilter
{
    static readonly Color Navy = Color.FromArgb(22, 39, 57);
    static readonly Color Ink = Color.FromArgb(30, 47, 63);
    static readonly Color Muted = Color.FromArgb(76, 92, 102);
    static readonly Color Teal = Color.FromArgb(0, 100, 97);
    static readonly Color Orange = Color.FromArgb(255, 158, 70);
    static readonly Color Paper = Color.FromArgb(249, 248, 244);
    static readonly Color Edge = Color.FromArgb(196, 203, 202);
    static readonly Color Mint = Color.FromArgb(225, 238, 233);

    static readonly string[] Actions = { "Left", "Right", "Accelerate", "Brake", "Handbrake",
        "ShiftUp", "ShiftDown", "Reverse", "CameraNext", "CameraPrev", "Pause", "WheelChange" };
    static readonly string[] Labels = { "Steer left", "Steer right", "Accelerate", "Brake", "Handbrake",
        "Shift up", "Shift down", "Reverse", "Next camera", "Previous camera", "Pause", "Change wheel" };
    static readonly int[] DefaultPad = { 17, 18, 16, 15, 11, 14, 13, 12, 10, 9, 5, 6 };
    static readonly int[] DefaultKeys = { 37, 39, 38, 40, 32, 65, 90, 162, 50, 49, 80, 13 };
    static readonly string[] Inputs = { "Unbound", "D-pad up", "D-pad down", "D-pad left", "D-pad right",
        "Start / Menu", "Back / View", "Left stick click", "Right stick click", "LB", "RB",
        "A", "B", "X", "Y", "LT", "RT", "Left stick left", "Left stick right",
        "Left stick up", "Left stick down", "Right stick left", "Right stick right",
        "Right stick up", "Right stick down" };

    const int WidthUnits = 836, HeightUnits = 606;
    readonly float scale;
    readonly string file;
    readonly ComboBox[] pads = new ComboBox[Actions.Length];
    readonly Button[] keys = new Button[Actions.Length];
    readonly int[] assigned = new int[Actions.Length], keyboard = new int[Actions.Length];
    readonly Label status, connection;
    readonly CheckBox controller, customKeys;
    readonly ComboBox player;
    readonly NumericUpDown deadzone, trigger, sensitivity, rumble;
    readonly Button save;
    readonly ToolTip hint = new ToolTip();
    readonly Timer poll = new Timer();
    int listening = -1;
    bool updating, valid;
    byte[] original;

    public ControlsForm(string gameRoot)
    {
        file = Path.Combine(Path.GetFullPath(gameRoot), @"Data\RCX-Controls.ini");
        Text = "Rally Championship Xtreme  |  Controls";
        StartPosition = FormStartPosition.CenterParent;
        FormBorderStyle = FormBorderStyle.FixedDialog;
        MaximizeBox = MinimizeBox = ShowInTaskbar = false;
        AutoScaleMode = AutoScaleMode.None;
        BackColor = Paper;
        ForeColor = Ink;
        DoubleBuffered = true;
        Size area = Screen.PrimaryScreen.WorkingArea.Size;
        using (Graphics g = CreateGraphics())
            scale = Math.Min(g.DpiX / 96f, Math.Min((area.Width - 36f) / WidthUnits, (area.Height - 54f) / HeightUnits));
        ClientSize = new Size(P(WidthUnits), P(HeightUnits));
        Font = Face(14, false);

        Panel header = Block(0, 0, WidthUnits, 70, Navy);
        Caption(header, "RALLY CHAMPIONSHIP XTREME", 22, 6, 380, 20, 12, true, Orange);
        Caption(header, "Driving controls", 20, 24, 370, 38, 26, true, Color.White);
        connection = Caption(header, "", 410, 15, 404, 40, 14, true, Mint);
        connection.TextAlign = ContentAlignment.MiddleRight;

        Panel table = Block(20, 86, 524, 427, Color.White);
        Caption(table, "ACTION", 12, 0, 145, 30, 12, true, Muted);
        Caption(table, "XBOX CONTROLLER", 163, 0, 176, 30, 12, true, Muted);
        Caption(table, "KEYBOARD", 350, 0, 152, 30, 12, true, Muted);
        for (int i = 0; i < Actions.Length; i++)
        {
            int row = i, y = 30 + 33*i;
            Caption(table, Labels[i], 12, y, 147, 33, 14, false, Ink);
            pads[i] = SelectBox(table, Inputs, 163, y + 4, 176, Labels[i] + " controller");
            pads[i].SelectedIndexChanged += delegate {
                if (!updating) Assign(false, row, pads[row].SelectedIndex);
            };
            keys[i] = ActionButton(table, "", 350, y + 3, 125, 27, false);
            keys[i].AccessibleName = Labels[i] + " key";
            keys[i].Click += delegate { CaptureKey(row); };
            keys[i].Leave += delegate { if (listening == row) StopCapture(); };
            Button clear = ActionButton(table, "\u00d7", 480, y + 3, 32, 27, false);
            clear.AccessibleName = "Clear " + Labels[i] + " key";
            hint.SetToolTip(clear, clear.AccessibleName);
            clear.Click += delegate { Assign(true, row, 0); };
        }

        Panel settings = Block(560, 86, 256, 288, Color.White);
        controller = Toggle(settings, "Enable Xbox controller", 7);
        Caption(settings, "Player", 14, 40, 79, 27, 14, false, Ink);
        player = SelectBox(settings, new[] { "Auto (last used)", "Player 1", "Player 2", "Player 3", "Player 4" },
                           99, 41, 141, "Controller player");
        controller.CheckedChanged += delegate { UpdateConnection(); };
        player.SelectedIndexChanged += delegate { UpdateConnection(); };
        deadzone = Percent(settings, "Stick deadzone", "Ignore small stick movements.", 76, 0, 50);
        trigger = Percent(settings, "Trigger threshold", "Ignore light trigger presses.", 128, 0, 50);
        sensitivity = Percent(settings, "Sensitivity", "100% is the standard response.", 180, 50, 150);
        rumble = Percent(settings, "Rumble", "Set to 0% to turn vibration off.", 232, 0, 100);

        Panel keyboardPanel = Block(560, 386, 256, 127, Mint);
        customKeys = Toggle(keyboardPanel, "Use custom keyboard bindings", 8);
        Caption(keyboardPanel, "Click a key, then press its replacement. Editing a key turns this on.",
                14, 40, 228, 55, 13, false, Ink);
        Caption(keyboardPanel, "Press Esc to cancel capture.", 14, 94, 228, 22, 13, true, Teal);

        status = Caption(this, "", 20, 515, WidthUnits - 40, 30, 13, false, Muted);
        status.AutoEllipsis = true;
        Block(0, 545, WidthUnits, 1, Edge);
        Panel foot = Block(0, 546, WidthUnits, 60, Color.White);
        ActionButton(foot, "Defaults", 20, 11, 105, 38, false).Click += delegate { LoadValues(null); };
        ActionButton(foot, "Revert", 134, 11, 90, 38, false).Click += delegate { Reload(); };
        Caption(foot, "Changes apply on the next launch.", 244, 11, 293, 38, 13, false, Muted);
        Button cancel = ActionButton(foot, "Cancel", 546, 11, 100, 38, false);
        cancel.DialogResult = DialogResult.Cancel;
        CancelButton = cancel;
        save = ActionButton(foot, "Save controls", 656, 11, 160, 38, true);
        save.Click += delegate { SaveControls(); };
        AcceptButton = save;
        Reload();
        poll.Interval = 100;
        poll.Tick += delegate { UpdateConnection(); };
        Shown += delegate { UpdateConnection(); poll.Start(); };
        Deactivate += delegate { StopCapture(); };
        FormClosed += delegate { StopCapture(); poll.Stop(); };
    }

    int P(int value) { return (int)Math.Round(value * scale); }
    Rectangle Box(int x, int y, int w, int h)
    {
        return Rectangle.FromLTRB(P(x), P(y), P(x + w), P(y + h));
    }
    Font Face(int size, bool bold)
    {
        return new Font("Segoe UI", size*scale, bold ? FontStyle.Bold : FontStyle.Regular, GraphicsUnit.Pixel);
    }
    Panel Block(int x, int y, int w, int h, Color fill)
    {
        Panel panel = new Panel { BackColor = fill, Bounds = Box(x, y, w, h) };
        Controls.Add(panel);
        return panel;
    }
    Label Caption(Control parent, string text, int x, int y, int w, int h, int size, bool bold, Color color)
    {
        Label label = new Label { Text = text, UseMnemonic = false, Bounds = Box(x,y,w,h),
            Font = Face(size,bold), TextAlign = ContentAlignment.MiddleLeft, ForeColor = color };
        parent.Controls.Add(label);
        return label;
    }
    Button ActionButton(Control parent, string title, int x, int y, int w, int h, bool primary)
    {
        Button b = new Button { Bounds = Box(x,y,w,h), Text = title, Font = Face(14,true),
            FlatStyle = FlatStyle.Flat, Cursor = Cursors.Hand, UseMnemonic = false,
            BackColor = primary ? Teal : Color.White, ForeColor = primary ? Color.White : Ink };
        b.FlatAppearance.BorderColor = primary ? Teal : Edge;
        b.FlatAppearance.MouseOverBackColor = primary ? Navy : Mint;
        parent.Controls.Add(b);
        return b;
    }
    ComboBox SelectBox(Control parent, string[] options, int x, int y, int w, string name)
    {
        ComboBox c = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, AccessibleName = name,
            Font = Face(14,false), ForeColor = Ink, Bounds = Box(x,y,w,26), MaxDropDownItems = 12 };
        c.Items.AddRange(options);
        parent.Controls.Add(c);
        return c;
    }
    CheckBox Toggle(Control parent, string text, int y)
    {
        CheckBox c = new CheckBox { Text = text, Bounds = Box(14,y,235,31),
            ForeColor = Teal, Font = Face(14,true), Cursor = Cursors.Hand };
        parent.Controls.Add(c);
        return c;
    }
    NumericUpDown Percent(Control parent, string title, string description, int y, int min, int max)
    {
        Caption(parent, title, 14, y, 145, 26, 14, true, Ink);
        NumericUpDown n = new NumericUpDown { Minimum = min, Maximum = max, Increment = 1,
            AccessibleName = title + " in percent", Bounds = Box(165,y,56,26),
            TextAlign = HorizontalAlignment.Center };
        parent.Controls.Add(n);
        Caption(parent, "%", 225, y, 24, 25, 14, false, Muted);
        Caption(parent, description, 14, y+26, 234, 24, 13, false, Muted);
        return n;
    }

    void Note(string text, bool error = false)
    {
        status.Text = text;
        status.ForeColor = error ? Color.FromArgb(153,63,15) : Muted;
        hint.SetToolTip(status,text);
    }
    void Instructions()
    {
        if (valid) Note("Choosing an input already in use swaps the two assignments. Select Unbound or click \u00d7 to clear.");
    }
    static string KeyName(int key)
    {
        switch ((Keys)key)
        {
            case Keys.None: return "Unbound";
            case Keys.LControlKey: return "Left Ctrl";
            case Keys.RControlKey: return "Right Ctrl";
            case Keys.LMenu: return "Left Alt";
            case Keys.RMenu: return "Right Alt";
            case Keys.LShiftKey: return "Left Shift";
            case Keys.RShiftKey: return "Right Shift";
            case Keys.Return: return "Enter";
            case Keys.Back: return "Backspace";
            case Keys.Prior: return "Page Up";
            case Keys.Next: return "Page Down";
            case Keys.Capital: return "Caps Lock";
            case Keys.OemMinus: return "-";
            case Keys.Oemplus: return "=";
            case Keys.Oemcomma: return ",";
            case Keys.OemPeriod: return ".";
        }
        if (key >= 48 && key <= 57) return ((char)key).ToString();
        return ((Keys)key).ToString();
    }
    void ShowAssignments()
    {
        updating = true;
        try {
            for (int i = 0; i < Actions.Length; i++)
            {
                pads[i].SelectedIndex = assigned[i];
                keys[i].Text = KeyName(keyboard[i]);
                keys[i].ForeColor = keyboard[i] == 0 ? Muted : Ink;
                keys[i].BackColor = Color.White;
                keys[i].FlatAppearance.MouseOverBackColor = Mint;
            }
        } finally { updating = false; }
    }
    void Assign(bool isKey, int row, int value)
    {
        StopCapture();
        int[] values = isKey ? keyboard : assigned;
        int other = value == 0 ? -1 : Array.IndexOf(values,value);
        if (isKey) customKeys.Checked = true;
        if (other >= 0 && other != row) values[other] = values[row];
        values[row] = value;
        ShowAssignments();
        if (!valid) return;
        if (other >= 0 && other != row) Note("Swapped " + Labels[row] + " and " + Labels[other] + ".");
        else Instructions();
    }
    void CaptureKey(int row)
    {
        if (!valid) return;
        if (listening == row) { StopCapture(); return; }
        StopCapture();
        listening = row;
        keys[row].Text = "Press a key";
        keys[row].BackColor = keys[row].FlatAppearance.MouseOverBackColor = Orange;
        keys[row].ForeColor = Navy;
        Note("Press one key for " + Labels[row] + ". Esc cancels.");
        Application.AddMessageFilter(this);
    }
    void StopCapture()
    {
        if (listening < 0) return;
        Application.RemoveMessageFilter(this);
        listening = -1;
        ShowAssignments();
        Instructions();
    }
    public bool PreFilterMessage(ref Message msg)
    {
        // Only consume keyboard input while a binding in this dialog has focus.
        if (listening < 0 || !ContainsFocus || (msg.Msg != 0x100 && msg.Msg != 0x104)) return false;
        int key = msg.WParam.ToInt32();
        long flags = msg.LParam.ToInt64();
        if ((flags & (1L<<30)) != 0) return true;
        if (key == 27) { StopCapture(); return true; }
        if (key == 16) key = ((flags>>16)&255)==0x36 ? 161 : 160;
        if (key == 17 || key == 18) key = (key == 17 ? 162 : 164) + (int)((flags>>24)&1);
        if (key >= 8 && key < 255) Assign(true,listening,key);
        return true;
    }

    [StructLayout(LayoutKind.Sequential)]
    struct State
    {
        public uint Packet;
        public ushort Buttons;
        public byte LT, RT;
        public short LX, LY, RX, RY;
    }
    [DllImport("xinput9_1_0.dll", EntryPoint="XInputGetState")]
    [DefaultDllImportSearchPaths(DllImportSearchPath.System32)]
    static extern uint ReadPad(uint index, out State state);
    readonly uint[] packets = new uint[4];
    int active = -1;
    string Preview(State pad)
    {
        string[] labels = { "Up", "Down", "Left", "Right", "Start", "Back", "LS", "RS",
                            "LB", "RB", "", "", "A", "B", "X", "Y" };
        List<string> inputs = new List<string>();
        for (int i=0; i<labels.Length; i++)
            if (labels[i].Length > 0 && (pad.Buttons & (1<<i))!=0) inputs.Add(labels[i]);
        int cutoff = (int)trigger.Value*255/100;
        if (pad.LT > cutoff) inputs.Add("LT " + (pad.LT*100/255) + "%");
        if (pad.RT > cutoff) inputs.Add("RT " + (pad.RT*100/255) + "%");
        int threshold = (int)deadzone.Value*32767/100;
        if (Math.Abs((int)pad.LX) > threshold) inputs.Add(pad.LX>0 ? "LS right" : "LS left");
        if (Math.Abs((int)pad.LY) > threshold) inputs.Add(pad.LY>0 ? "LS up" : "LS down");
        if (Math.Abs((int)pad.RX) > threshold) inputs.Add(pad.RX>0 ? "RS right" : "RS left");
        if (Math.Abs((int)pad.RY) > threshold) inputs.Add(pad.RY>0 ? "RS up" : "RS down");
        return String.Join(" + ",inputs.Take(3));
    }
    void UpdateConnection()
    {
        if (updating || player.SelectedIndex < 0) return;
        int count = 0, first = -1;
        var states = new State[4];
        bool activePresent = false;
        try {
            for (int i=0; i<4; i++) {
                if (ReadPad((uint)i, out states[i]) != 0) continue;
                if (first < 0) first = i;
                count++;
                if (active == i) activePresent = true;
                if (states[i].Packet != packets[i] && Preview(states[i]).Length != 0) {
                    active = i;
                    activePresent = true;
                }
                packets[i] = states[i].Packet;
            }
            if (!activePresent) active = first;
            int slot = player.SelectedIndex==0 ? active : player.SelectedIndex-1;
            string detail = "";
            if (slot < 0 || ReadPad((uint)slot, out states[slot])!=0) {
                connection.Text = slot < 0 ? "No Xbox controller connected" : "Player " + (slot+1) + " is disconnected";
                return;
            }
            detail = Preview(states[slot]);
            if (detail.Length==0) detail = count>1 ? count + " controllers connected" : "Connected";
            connection.Text = "Player " + (slot+1) + "   \u00b7   " + detail;
        }
        catch (DllNotFoundException) { connection.Text = "Controller preview unavailable"; poll.Stop(); }
        catch (EntryPointNotFoundException) { connection.Text = "Controller preview unavailable"; poll.Stop(); }
    }

    static void Check(bool ok, string issue)
    {
        if (!ok) throw new InvalidDataException(issue);
    }
    byte[] ReadSettings()
    {
        for (var dir = new DirectoryInfo(Path.GetDirectoryName(file)); dir!=null; dir=dir.Parent)
            Check(dir.Exists && (dir.Attributes & FileAttributes.ReparsePoint)==0,
                  "Select a local game folder without linked directories.");
        try {
            var flags = File.GetAttributes(file);
            Check((flags & (FileAttributes.Directory|FileAttributes.ReparsePoint))==0,
                  "The controls path is not a regular settings file.");
            Check(new FileInfo(file).Length <= 32768,"The controls file is unexpectedly large.");
            return File.ReadAllBytes(file);
        }
        catch (FileNotFoundException) { return null; }
    }
    // Preserve comments in recognized settings files. Refuse to overwrite
    // unknown sections, unknown fields, malformed values or changed files.
    static readonly string[] Fields = { "Enabled","Keyboard","Player","Deadzone","Trigger","Sensitivity","Rumble" };
    static int ReadValue(Dictionary<string,int> data, string key, int fallback, int low, int high)
    {
        int value;
        if (!data.TryGetValue(key,out value)) return fallback;
        Check(value >= low && value <= high, "Unsupported setting for " + key + ".");
        return value;
    }
    static string[] Names(string section) { return section=="Controller" ? Fields : Actions; }
    static readonly string[] Sections = { "Controller", "Pad", "Keys" };
    static Dictionary<string,int> Decode(byte[] raw)
    {
        var data = new Dictionary<string,int>(StringComparer.OrdinalIgnoreCase);
        if (raw==null) return data;
        Check(raw.All(b=>b==9 || b==10 || b==13 || (b>=32 && b<127)), "Unknown controls file encoding.");
        string section = null;
        var seen = new HashSet<string>();
        foreach (string line in Encoding.ASCII.GetString(raw).Split('\n'))
        {
            string s = line.Trim();
            if (s.Length==0 || s[0]==';' || s[0]=='#') continue;
            if (s[0]=='[' && s.EndsWith("]"))
            {
                string name = s.Substring(1,s.Length-2).Trim();
                section = Sections.FirstOrDefault(x=>String.Equals(x,name,StringComparison.OrdinalIgnoreCase));
                Check(section!=null && seen.Add(section), "Unknown or duplicate controls section.");
                continue;
            }
            int split = s.IndexOf('=');
            Check(section!=null && split>0, "Unrecognized controls file.");
            string key = s.Substring(0,split).Trim();
            Check(Names(section).Contains(key,StringComparer.OrdinalIgnoreCase),"Unknown controls setting.");
            string field = section+"."+key;
            int value;
            Check(Int32.TryParse(s.Substring(split+1).Trim(),NumberStyles.None,CultureInfo.InvariantCulture,out value)
                  && !data.ContainsKey(field),"Invalid or duplicate setting for "+field+".");
            data.Add(field,value);
        }
        Check(data.Count!=0, "The controls file is unrecognized.");
        return data;
    }
    void LoadValues(byte[] raw)
    {
        var data = Decode(raw);
        updating = true;
        try {
            controller.Checked = ReadValue(data,"Controller.Enabled",1,0,1)!=0;
            customKeys.Checked = ReadValue(data,"Controller.Keyboard",0,0,1)!=0;
            player.SelectedIndex = ReadValue(data,"Controller.Player",0,0,4);
            deadzone.Value = ReadValue(data,"Controller.Deadzone",15,0,50);
            trigger.Value = ReadValue(data,"Controller.Trigger",5,0,50);
            sensitivity.Value = ReadValue(data,"Controller.Sensitivity",100,50,150);
            rumble.Value = ReadValue(data,"Controller.Rumble",75,0,100);
            for (int i=0; i<Actions.Length; i++)
            {
                assigned[i] = ReadValue(data,"Pad."+Actions[i],DefaultPad[i],0,Inputs.Length-1);
                keyboard[i] = ReadValue(data,"Keys."+Actions[i],DefaultKeys[i],0,254);
            }
        } finally { updating = false; }
        ShowAssignments();
        UpdateConnection();
        Instructions();
    }
    void Reload()
    {
        try {
            original = ReadSettings();
            save.Enabled = valid = true;
            LoadValues(original);
        }
        catch (Exception ex) {
            save.Enabled = valid = false;
            LoadValues(null);
            Note("Save disabled. " + ex.Message + " Fix the file and click Revert.",true);
        }
    }
    byte[] Encode()
    {
        var output = new StringBuilder();
        if (original!=null)
            foreach (string line in Encoding.ASCII.GetString(original).Split('\n'))
                if (line.TrimStart().StartsWith(";") || line.TrimStart().StartsWith("#"))
                    output.AppendLine(line.TrimEnd('\r'));
        int[] settings = { controller.Checked?1:0, customKeys.Checked?1:0, player.SelectedIndex,
                           (int)deadzone.Value, (int)trigger.Value, (int)sensitivity.Value, (int)rumble.Value };
        foreach (string section in Sections)
        {
            int[] values = section=="Controller" ? settings : section=="Pad" ? assigned : keyboard;
            if (section!="Controller")
                Check(!values.Where(x=>x!=0).GroupBy(x=>x).Any(g=>g.Count()>1),
                      "Clear or reassign duplicate inputs in "+section+".");
            output.AppendLine("["+section+"]");
            for (int i=0; i<values.Length; i++)
                output.AppendLine(Names(section)[i]+"="+values[i].ToString(CultureInfo.InvariantCulture));
            output.AppendLine();
        }
        return Encoding.ASCII.GetBytes(output.ToString());
    }
    void WriteSettings()
    {
        Check(valid,"Check the existing controls file first.");
        byte[] bytes = Encode();
        byte[] now = ReadSettings();
        Check(now==null ? original==null : original!=null && now.SequenceEqual(original),
              "Settings changed outside this window. Click Revert to load the latest settings.");
        string temp = file+"."+Guid.NewGuid().ToString("N")+".tmp";
        bool created = false;
        try {
            using (var stream = new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None))
            {
                created = true;
                stream.Write(bytes,0,bytes.Length);
                stream.Flush(true);
            }
            if (original==null) File.Move(temp,file);
            else File.Replace(temp,file,null);
            created = false;
            original = bytes;
        } finally {
            if (created) File.Delete(temp);
        }
    }
    void SaveControls()
    {
        try {
            WriteSettings();
            DialogResult = DialogResult.OK;
        }
        catch (Exception ex) {
            MessageBox.Show(this,ex.Message,"Could not save controls",MessageBoxButtons.OK,MessageBoxIcon.Warning);
        }
    }
    protected override void Dispose(bool disposing)
    {
        if (disposing) {
            if (listening>=0) Application.RemoveMessageFilter(this);
            poll.Dispose();
            hint.Dispose();
        }
        base.Dispose(disposing);
    }
}
