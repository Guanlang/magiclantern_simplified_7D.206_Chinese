using System;
using System.Drawing;
using System.IO;
using System.Threading.Tasks;
using System.Windows.Forms;

sealed class Studio : Form
{
    static readonly Color Ink = Color.FromArgb(20, 22, 24);
    static readonly Color Rail = Color.FromArgb(32, 35, 38);
    static readonly Color Tile = Color.FromArgb(46, 50, 53);
    static readonly Color Hint = Color.FromArgb(184, 189, 192);
    static readonly Color Gold = Color.FromArgb(248, 191, 108);
    readonly PictureBox view = new PictureBox();
    readonly Panel controls = new Panel();
    readonly ListBox looks = new ListBox();
    readonly TrackBar strength, ev, grain;
    readonly Label caption, status, blank;
    readonly Label[] values = new Label[3];
    readonly Button open, save, compare;
    string path;
    Bitmap full, small, preview;
    int look = -1;
    bool busy;

    [STAThread]
    static void Main(string[] args)
    {
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        using (var app = new Studio())
        {
            if (args.Length > 0) app.Shown += delegate { app.OpenPhoto(args[0]); };
            Application.Run(app);
        }
    }

    Label TextAt(Control parent, string text, int x, int y, int w, int h,
                 int size, Color color, bool bold = false)
    {
        var label = new Label {
            Text = text, AutoEllipsis = true, UseMnemonic = false,
            Font = new Font("Microsoft YaHei UI", size,
                bold ? FontStyle.Bold : FontStyle.Regular, GraphicsUnit.Pixel),
            ForeColor = color, TextAlign = ContentAlignment.MiddleLeft
        };
        label.SetBounds(x, y, w, h);
        parent.Controls.Add(label);
        return label;
    }

    Button ActionAt(Control parent, string text, int x, int y, int w, int h,
                    EventHandler click)
    {
        var button = new Button {
            FlatStyle = FlatStyle.Flat, Text = text, Cursor = Cursors.Hand,
            ForeColor = Color.WhiteSmoke, BackColor = Tile, TabStop = true
        };
        button.FlatAppearance.BorderSize = 0;
        button.SetBounds(x, y, w, h);
        button.Click += click;
        parent.Controls.Add(button);
        return button;
    }

    TrackBar Slider(string label, int index, int min, int max, int init)
    {
        int y = 300 + index * 62;
        TextAt(controls, label, 20, y, 135, 23, 14, Hint);
        values[index] = TextAt(controls, "", 161, y, 90, 23, 14, Color.White);
        values[index].TextAlign = ContentAlignment.MiddleRight;
        var bar = new TrackBar {
            Minimum = min, Maximum = max, Value = init, TickStyle = TickStyle.None,
            AutoSize = false, SmallChange = 1, LargeChange = max == 6 ? 1 : 10,
            AccessibleName = label
        };
        bar.SetBounds(13, y + 25, 245, 30);
        bar.ValueChanged += delegate { UpdatePreview(); };
        controls.Controls.Add(bar);
        return bar;
    }

    public Studio()
    {
        Text = "FilmLab  /  胶片暗房  ·  EOS 7D";
        Font = new Font("Microsoft YaHei UI", 14, FontStyle.Regular, GraphicsUnit.Pixel);
        AutoScaleMode = AutoScaleMode.None;
        StartPosition = FormStartPosition.CenterScreen;
        BackColor = Ink;
        MinimumSize = new Size(840, 668);
        ClientSize = new Size(1136, 710);
        KeyPreview = true;
        AllowDrop = true;
        var head = new Panel { Dock = DockStyle.Top, Height = 61, BackColor = Rail };
        var foot = new Panel { Dock = DockStyle.Bottom, Height = 39, BackColor = Ink };
        controls.Dock = DockStyle.Right;
        controls.Width = 272;
        controls.AutoScroll = true;
        controls.BackColor = Rail;
        var stage = new Panel { Dock = DockStyle.Fill, Padding = new Padding(20, 20, 20, 0) };
        view.Dock = DockStyle.Fill;
        view.SizeMode = PictureBoxSizeMode.Zoom;
        stage.Controls.Add(view);
        Controls.Add(stage);
        Controls.Add(controls);
        Controls.Add(foot);
        Controls.Add(head);
        TextAt(head, "FILMLAB   /   7D", 20, 10, 170, 40, 18, Gold, true);
        caption = TextAt(head, "胶片暗房", 200, 10, head.Width - 358, 40, 14, Hint);
        caption.Anchor = AnchorStyles.Left | AnchorStyles.Top | AnchorStyles.Right;
        open = ActionAt(head, "打开照片   Ctrl+O", head.Width - 154, 12, 135, 37,
                        delegate { Choose(); });
        open.Anchor = AnchorStyles.Top | AnchorStyles.Right;
        status = TextAt(foot, "本地处理    /    原片只读    /    仅支持普通照片，暂不合成 Dual ISO",
                        18, 0, foot.Width - 35, 37, 13, Hint);
        status.Anchor = AnchorStyles.Left | AnchorStyles.Top | AnchorStyles.Right;
        blank = TextAt(view, "拖入 JPG 或 CR2 照片，开始调色", 0, 0, 500, 60, 20, Hint);
        blank.Dock = DockStyle.Fill;
        blank.TextAlign = ContentAlignment.MiddleCenter;
        blank.Cursor = Cursors.Hand;
        blank.Click += delegate { Choose(); };
        TextAt(controls, "胶片模拟", 20, 6, 120, 31, 16, Color.WhiteSmoke, true);
        TextAt(controls, "1 – 9 / 0  选中", 150, 6, 110, 31, 12, Hint);
        looks.SetBounds(20, 40, 232, 211);
        looks.IntegralHeight = false;
        looks.BorderStyle = BorderStyle.None;
        looks.BackColor = Tile;
        looks.ForeColor = Color.WhiteSmoke;
        looks.AccessibleName = "可用胶片";
        for (int i = 0; i < Photo.Names.Length; i++)
            looks.Items.Add((i + 1).ToString("00") + "  " + Photo.Names[i] + "   " + Photo.Styles[i]);
        controls.Controls.Add(looks);
        ActionAt(controls, "应用  Enter", 20, 256, 114, 33, delegate {
            if (looks.SelectedIndex >= 0) SelectLook(looks.SelectedIndex);
        });
        ActionAt(controls, "取消  Esc", 140, 256, 112, 33, delegate { looks.SelectedIndex = look; });
        strength = Slider("滤镜强度", 0, 0, 100, 100);
        ev = Slider("曝光补偿", 1, -6, 6, 0);
        grain = Slider("颗粒", 2, 0, 100, 0);
        ActionAt(controls, "重置参数", 20, 488, 104, 36, delegate {
            strength.Value = 100;
            ev.Value = 0;
            grain.Value = 0;
        });
        compare = ActionAt(controls, "导出对比图", 132, 488, 120, 36,
                           delegate { Export(true); });
        save = ActionAt(controls, "另存全尺寸 JPG", 20, 532, 232, 42,
                        delegate { Export(false); });
        save.BackColor = Gold;
        save.ForeColor = Ink;
        TextAt(controls, "按住照片或空格键查看原图", 25, 578, 230, 24, 13, Hint);
        view.MouseDown += delegate { Original(true); };
        view.MouseUp += delegate { Original(false); };
        view.MouseCaptureChanged += delegate { Original(false); };
        Deactivate += delegate { Original(false); };
        KeyDown += OnKey;
        KeyUp += delegate(object sender, KeyEventArgs e) {
            if (e.KeyCode == Keys.Space) { Original(false); e.Handled = true; }
        };
        DragEnter += delegate(object s, DragEventArgs e) {
            if (!busy && e.Data.GetDataPresent(DataFormats.FileDrop))
                e.Effect = DragDropEffects.Copy;
        };
        DragDrop += delegate(object s, DragEventArgs e) {
            var files = e.Data.GetData(DataFormats.FileDrop) as string[];
            if (files != null && files.Length > 0) OpenPhoto(files[0]);
        };
        FormClosing += delegate(object s, FormClosingEventArgs e) {
            if (busy && e.CloseReason == CloseReason.UserClosing) e.Cancel = true;
        };
        looks.SelectedIndex = 0;
        UpdatePreview();
        save.Enabled = compare.Enabled = false;
    }

    void OnKey(object sender, KeyEventArgs e)
    {
        if (busy) return;
        if (e.Control && e.KeyCode == Keys.O) Choose();
        else if (e.Control && e.KeyCode == Keys.S) Export(false);
        else if (e.KeyCode == Keys.Space) Original(true);
        else if (e.KeyCode >= Keys.D1 && e.KeyCode <= Keys.D9)
            looks.SelectedIndex = e.KeyCode - Keys.D1;
        else if (e.KeyCode == Keys.D0) looks.SelectedIndex = 9;
        else if (e.KeyCode == Keys.Enter && looks.SelectedIndex >= 0)
            SelectLook(looks.SelectedIndex);
        else if (e.KeyCode == Keys.Escape) looks.SelectedIndex = look;
        else return;
        e.Handled = true;
        if (e.KeyCode != Keys.Space) e.SuppressKeyPress = true;
    }

    void Original(bool show)
    {
        if (small == null || busy || Disposing || IsDisposed) return;
        view.Image = show || look < 0 ? small : preview;
    }

    void SelectLook(int index)
    {
        look = index;
        looks.SelectedIndex = look;
        UpdatePreview();
        save.Enabled = !busy && full != null;
    }

    void UpdatePreview()
    {
        values[0].Text = strength.Value + "%";
        values[1].Text = Photo.Ev(ev.Value);
        values[2].Text = grain.Value.ToString();
        if (small == null) return;
        if (look < 0)
        {
            view.Image = small;
            status.Text = "原图    /    在右侧选中胶片，按 Enter 应用，按 Esc 取消";
            return;
        }
        var next = Photo.Apply(small, look, strength.Value, ev.Value, grain.Value);
        view.Image = next;
        if (preview != null) preview.Dispose();
        preview = next;
        status.Text = Photo.Styles[look] + "    /    缩放预览    ·    原片只读    ·    暂不合成 Dual ISO";
    }

    void Choose()
    {
        if (busy) return;
        using (var dialog = new OpenFileDialog { Filter = "照片|*.jpg;*.jpeg;*.cr2" })
            if (dialog.ShowDialog(this) == DialogResult.OK) OpenPhoto(dialog.FileName);
    }

    void SetBusy(bool state)
    {
        if (state) busy = true;
        open.Enabled = !state;
        controls.Enabled = !state;
        compare.Enabled = !state && full != null;
        save.Enabled = compare.Enabled && look >= 0;
        UseWaitCursor = state;
        busy = state;
    }

    void Error(Exception ex)
    {
        status.Text = "操作未完成";
        MessageBox.Show(this, ex.Message, "FilmLab", MessageBoxButtons.OK, MessageBoxIcon.Warning);
    }

    async void OpenPhoto(string file)
    {
        if (busy) return;
        SetBusy(true);
        status.Text = "正在解码    /    " + Path.GetFileName(file);
        Bitmap next = null;
        try
        {
            next = await Task.Run(() => Photo.Open(file));
            var scaled = await Task.Run(() => Photo.Resize(next, 1440, 1080));
            view.Image = null;
            if (full != null) full.Dispose();
            if (small != null) small.Dispose();
            full = next;
            next = null;
            small = scaled;
            path = file;
            blank.Visible = false;
            caption.Text = Path.GetFileName(path) + "     /     " + full.Width + " × " + full.Height;
            UpdatePreview();
        }
        catch (Exception ex) { Error(ex); }
        finally
        {
            if (next != null) next.Dispose();
            SetBusy(false);
        }
    }

    async void Export(bool sheet)
    {
        if (busy || full == null || (!sheet && look < 0)) return;
        using (var dialog = new SaveFileDialog { Filter = "JPEG|*.jpg", DefaultExt = "jpg",
            FileName = Path.GetFileNameWithoutExtension(path) + "_" +
                       Path.GetExtension(path).Substring(1) + "_" +
                       (sheet ? "compare" : Photo.Tags[look]) + ".jpg",
            OverwritePrompt = false })
        {
            if (dialog.ShowDialog(this) != DialogResult.OK) return;
            int s = strength.Value, e = ev.Value, g = grain.Value;
            string dest = dialog.FileName;
            SetBusy(true);
            status.Text = "正在导出…";
            try
            {
                await Task.Run(delegate {
                    using (var result = sheet ? Sheet.Make(full, path, s, e, g)
                                              : Photo.Apply(full, look, s, e, g))
                        Photo.Save(result, dest);
                });
                status.Text = "已保存    /    " + dest;
            }
            catch (Exception ex) { Error(ex); }
            finally { SetBusy(false); }
        }
    }

    protected override void Dispose(bool disposing)
    {
        if (disposing && !IsDisposed)
        {
            view.Image = null;
            if (preview != null) preview.Dispose();
            if (small != null) small.Dispose();
            if (full != null) full.Dispose();
            small = preview = full = null;
        }
        base.Dispose(disposing);
    }
}
