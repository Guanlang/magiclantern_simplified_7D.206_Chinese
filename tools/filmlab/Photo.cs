using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;

static class Photo
{
    public static readonly string[] Names = {
        "经典正片", "经典负片", "鲜艳反转片", "银盐黑白", "浓郁反转片",
        "金色负片", "日系清新", "自然日光", "柔和正片", "人像负片"
    };
    public static readonly string[] Styles = {
        "Classic Chrome", "Classic Negative", "Velvia", "Acros", "Velvia 50",
        "Kodak Gold 200", "Japanese Air", "REALA ACE", "ASTIA", "Portra 400"
    };
    public static readonly string[] Tags = {
        "chrome", "negative", "velvia", "acros", "velvia50",
        "gold200", "japanese-air", "reala-ace", "astia", "portra400"
    };
    public const PixelFormat Format = PixelFormat.Format24bppRgb;

    [DllImport("film.dll", CallingConvention = CallingConvention.Cdecl)]
    static extern int render(IntPtr src, int srcStep, IntPtr dst, int dstStep,
        int width, int height, int look, int strength, int ev, int grain);

    public static Bitmap Open(string file)
    {
        string ext = Path.GetExtension(file).ToLowerInvariant();
        if (ext == ".cr2") return Raw.Decode(Path.GetFullPath(file));
        if (ext != ".jpg" && ext != ".jpeg")
            throw new InvalidDataException("请选择一张普通 JPG 或 CR2 照片。");
        using (var img = Image.FromFile(file, true))
        {
            if (img.RawFormat.Guid != ImageFormat.Jpeg.Guid)
                throw new InvalidDataException("无效的 JPEG 文件。");
            if (Array.IndexOf(img.PropertyIdList, 0x112) >= 0)
            {
                byte[] tag = img.GetPropertyItem(0x112).Value;
                // EXIF 1..8 in System.Drawing RotateFlipType order.
                int[] turns = { 0, 0, 4, 2, 6, 5, 1, 7, 3 };
                if (tag.Length >= 2 && tag[0] > 1 && tag[0] <= 8)
                    img.RotateFlip((RotateFlipType)turns[tag[0]]);
            }
            return Resize(img, img.Width, img.Height);
        }
    }

    public static Size Fit(Size s, int w, int h)
    {
        double k = Math.Min(1.0, Math.Min((double)w / s.Width, (double)h / s.Height));
        return new Size(Math.Max(1, (int)Math.Round(s.Width * k)),
                        Math.Max(1, (int)Math.Round(s.Height * k)));
    }

    public static Bitmap Resize(Image image, int w, int h)
    {
        Size s = Fit(image.Size, w, h);
        var copy = new Bitmap(s.Width, s.Height, Format);
        using (var g = Graphics.FromImage(copy))
        using (var attributes = new ImageAttributes())
        {
            g.InterpolationMode = InterpolationMode.HighQualityBicubic;
            g.PixelOffsetMode = PixelOffsetMode.Half;
            attributes.SetWrapMode(WrapMode.TileFlipXY);
            g.DrawImage(image, new Rectangle(Point.Empty, s), 0, 0,
                        image.Width, image.Height, GraphicsUnit.Pixel, attributes);
        }
        return copy;
    }

    public static Bitmap Apply(Bitmap input, int look, int strength, int ev, int grain)
    {
        var area = new Rectangle(Point.Empty, input.Size);
        var output = new Bitmap(area.Width, area.Height, Format);
        try
        {
            var src = input.LockBits(area, ImageLockMode.ReadOnly, Format);
            try
            {
                var dst = output.LockBits(area, ImageLockMode.WriteOnly, Format);
                try
                {
                    if (render(src.Scan0, src.Stride, dst.Scan0, dst.Stride,
                               area.Width, area.Height, look, strength, ev, grain) != 0)
                        throw new ArgumentException("滤镜参数超出范围。");
                }
                finally { output.UnlockBits(dst); }
            }
            finally { input.UnlockBits(src); }
            return output;
        }
        catch { output.Dispose(); throw; }
    }

    public static string Ev(int n)
    {
        return (n / 3.0).ToString("+0.0;-0.0;0.0") + " EV";
    }

    // Never truncate an existing file. Publish only a finished encode.
    public static void Save(Bitmap image, string dest)
    {
        dest = Path.GetFullPath(dest);
        if (File.Exists(dest)) throw new IOException("文件已存在。请另取文件名。");
        string tmp = Path.Combine(Path.GetDirectoryName(dest), Path.GetRandomFileName());
        var jpeg = ImageCodecInfo.GetImageEncoders().First(c => c.MimeType == "image/jpeg");
        using (var settings = new EncoderParameters(1))
        {
            settings.Param[0] = new EncoderParameter(Encoder.Quality, 95L);
            using (var stream = new FileStream(tmp, FileMode.CreateNew, FileAccess.Write))
            {
                try { image.Save(stream, jpeg, settings); }
                catch { stream.Close(); File.Delete(tmp); throw; }
            }
            try { File.Move(tmp, dest); }
            finally { if (File.Exists(tmp)) File.Delete(tmp); }
        }
    }
}
