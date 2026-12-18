using System;
using System.Drawing;
using System.Drawing.Text;
using System.IO;

static class Sheet
{
    static readonly Color Paper = Color.FromArgb(245, 244, 238);
    static readonly Color Ink = Color.FromArgb(28, 32, 34);

    static void Line(Graphics g, string text, int x, int y, int size, Color color,
                     bool bold = false)
    {
        using (var font = new Font("Microsoft YaHei UI", size,
                    bold ? FontStyle.Bold : FontStyle.Regular, GraphicsUnit.Pixel))
        using (var brush = new SolidBrush(color))
            g.DrawString(text, font, brush, x, y);
    }

    // All looks and the reference share one decode and reduction.
    public static Bitmap Make(Bitmap full, string path, int strength, int ev, int grain)
    {
        bool portrait = full.Width < full.Height;
        using (var small = Photo.Resize(full, portrait ? 480 : 720, portrait ? 720 : 560))
        {
            int w = Math.Max(460, small.Width), h = Math.Max(320, small.Height);
            int gap = 22, margin = 38, label = 56;
            int cols = portrait ? 4 : 3;
            int rows = (Photo.Names.Length + 2 + cols - 1) / cols;
            var result = new Bitmap(2 * margin + cols * (w + gap) - gap,
                2 * margin + rows * (h + label + gap) - gap, Photo.Format);
            using (var g = Graphics.FromImage(result))
            {
                g.Clear(Paper);
                g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;
                for (int i = -1; i < Photo.Names.Length; ++i)
                {
                    int col = (i + 1) % cols, row = (i + 1) / cols;
                    int x = margin + col * (w + gap);
                    int y = margin + row * (h + label + gap);
                    using (var img = i < 0 ? null : Photo.Apply(small, i, strength, ev, grain))
                        g.DrawImageUnscaled(img ?? small, x + (w - small.Width) / 2,
                                            y + (h - small.Height) / 2);
                    string title = i < 0 ? "00    未调色  /  " + Path.GetExtension(path).Substring(1).ToUpperInvariant()
                        : (i + 1).ToString("00") + "    " + Photo.Names[i] + "  /  " + Photo.Styles[i];
                    Line(g, title, x, y + h + 10, 23, Ink, true);
                }
                int top = margin + (rows - 1) * (h + label + gap);
                int card = margin + (cols - 1) * (w + gap);
                using (var brush = new SolidBrush(Ink))
                    g.FillRectangle(brush, card, top, w, h);
                int left = card + 26, center = top + h / 2;
                Line(g, "F I L M L A B    /    7 D", left, center - 130, 20,
                     Color.FromArgb(247, 187, 94), true);
                Line(g, "胶片暗房", left - 3, center - 85, 45, Paper, true);
                string name = Path.GetFileName(path);
                if (name.Length > 22) name = name.Substring(0, 16) + "…" + Path.GetExtension(path);
                Line(g, name + "   ·   " + full.Width + " × " + full.Height,
                     left, center + 1, 20, Paper);
                Line(g, "强度 " + strength + "%     " + Photo.Ev(ev) + "     颗粒 " + grain,
                     left, center + 43, 20, Paper);
                Line(g, "原创模拟配方    /    预览样张", left, center + 100,
                     18, Color.FromArgb(180, 183, 180));
            }
            return result;
        }
    }
}
