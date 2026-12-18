using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;

// Desktop adapter for the LibRaw C API. The camera port supplies its own RGB.
static class Raw
{
    const string Lib = "libraw.dll";
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern IntPtr LoadLibraryEx(string path, IntPtr reserved, uint flags);

    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] static extern IntPtr libraw_init(uint flags);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] static extern void libraw_close(IntPtr raw);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Unicode, ExactSpelling = true)]
    static extern int libraw_open_wfile(IntPtr raw, string file);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] static extern int libraw_unpack(IntPtr raw);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] static extern float libraw_get_cam_mul(IntPtr raw, int i);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] static extern void libraw_set_user_mul(IntPtr raw, int i, float v);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] static extern void libraw_set_output_color(IntPtr raw, int v);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] static extern void libraw_set_output_bps(IntPtr raw, int v);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] static extern void libraw_set_gamma(IntPtr raw, int i, float v);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] static extern int libraw_dcraw_process(IntPtr raw);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] static extern IntPtr libraw_dcraw_make_mem_image(IntPtr raw, out int err);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] static extern void libraw_dcraw_clear_mem(IntPtr memory);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] static extern IntPtr libraw_strerror(int error);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)] static extern IntPtr libraw_version();

    static IntPtr library;
    public static string Version { get; private set; }

    static void Load()
    {
        if (library != IntPtr.Zero) return;
        string dir = AppDomain.CurrentDomain.BaseDirectory;
        string file = Environment.GetEnvironmentVariable("FILMLAB_LIBRAW");
        string config = Path.Combine(dir, "libraw.path");
        if (String.IsNullOrWhiteSpace(file))
            file = Path.Combine(dir, Lib);
        if (!File.Exists(file) && File.Exists(config))
            file = File.ReadAllText(config).Trim();
        if (!File.Exists(file) || !Path.IsPathRooted(file) ||
            !String.Equals(Path.GetFileName(file), Lib, StringComparison.OrdinalIgnoreCase))
            throw new IOException("读取 CR2 需要 同位数的 libraw.dll。请查看使用说明，或打开同名 JPG。");
        // Search only the selected library directory and System32 for dependencies.
        library = LoadLibraryEx(Path.GetFullPath(file), IntPtr.Zero, 0x900);
        if (library == IntPtr.Zero)
            throw new IOException("无法加载 同位数的 LibRaw，Windows 错误 " + Marshal.GetLastWin32Error());
        Version = Marshal.PtrToStringAnsi(libraw_version());
    }

    static void Check(int result)
    {
        if (result != 0)
            throw new IOException("CR2 解码失败 · " + Marshal.PtrToStringAnsi(libraw_strerror(result)));
    }

    public static Bitmap Decode(string path)
    {
        Load();
        IntPtr raw = libraw_init(0);
        if (raw == IntPtr.Zero) throw new OutOfMemoryException();
        IntPtr memory = IntPtr.Zero;
        try
        {
            Check(libraw_open_wfile(raw, path));
            Check(libraw_unpack(raw));
            float[] wb = new float[4];
            for (int i = 0; i < 4; ++i) wb[i] = libraw_get_cam_mul(raw, i);
            if (wb[0] > 0 && wb[1] > 0 && wb[2] > 0)
            {
                if (!(wb[3] > 0)) wb[3] = wb[1];
                for (int i = 0; i < 4; ++i) libraw_set_user_mul(raw, i, wb[i]);
            }
            libraw_set_output_color(raw, 1);
            libraw_set_output_bps(raw, 8);
            libraw_set_gamma(raw, 0, 1f / 2.4f);
            libraw_set_gamma(raw, 1, 12.92f);
            Check(libraw_dcraw_process(raw));
            int err;
            memory = libraw_dcraw_make_mem_image(raw, out err);
            Check(err);
            return CopyPixels(memory);
        }
        finally
        {
            if (memory != IntPtr.Zero) libraw_dcraw_clear_mem(memory);
            libraw_close(raw);
        }
    }

    // libraw_processed_image_t has a 16-byte header followed by packed RGB.
    static unsafe Bitmap CopyPixels(IntPtr ptr)
    {
        if (ptr == IntPtr.Zero) throw new IOException("RAW 解码没有返回图像。");
        int width = Marshal.ReadInt16(ptr, 6), height = Marshal.ReadInt16(ptr, 4);
        if (width <= 0 || height <= 0 || Marshal.ReadInt32(ptr) != 2 ||
            Marshal.ReadInt16(ptr, 8) != 3 || Marshal.ReadInt16(ptr, 10) != 8 ||
            Marshal.ReadInt32(ptr, 12) != (long)width * height * 3)
            throw new IOException("需要三通道 8 位 RGB 格式的 RAW 解码结果。");

        var bmp = new Bitmap(width, height, Photo.Format);
        var data = bmp.LockBits(new Rectangle(0, 0, width, height),
                                ImageLockMode.WriteOnly, Photo.Format);
        try
        {
            byte* src = (byte*)ptr + 16;
            for (int y = 0; y < height; y++)
            {
                byte* dst = (byte*)data.Scan0 + y * data.Stride;
                for (int x = 0; x < width; x++, src += 3, dst += 3)
                {
                    dst[0] = src[2];
                    dst[1] = src[1];
                    dst[2] = src[0];
                }
            }
        }
        finally { bmp.UnlockBits(data); }
        return bmp;
    }
}
