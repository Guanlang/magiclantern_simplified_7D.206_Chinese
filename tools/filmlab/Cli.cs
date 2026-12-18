using System;
using System.Diagnostics;
using System.Drawing;
using System.IO;

static class Cli
{
    static int Main(string[] args)
    {
        if ((args.Length != 3 && args.Length != 6) ||
            (args[0] != "--all" && args[0] != "--compare"))
        {
            Console.Error.WriteLine("FilmLab.Cli.exe --compare|--all INPUT OUTPUT_DIR [STRENGTH EV_THIRDS GRAIN]");
            return 2;
        }
        try
        {
            int strength = args.Length == 6 ? int.Parse(args[3]) : 100;
            int ev = args.Length == 6 ? int.Parse(args[4]) : 0;
            int grain = args.Length == 6 ? int.Parse(args[5]) : 0;
            if (strength < 0 || strength > 100 || ev < -6 || ev > 6 || grain < 0 || grain > 100)
                throw new ArgumentException("Expected 0..100, -6..6, 0..100.");
            string source = args[1];
            string stem = Path.Combine(args[2], Path.GetFileNameWithoutExtension(source)
                + "_" + Path.GetExtension(source).TrimStart('.').ToUpperInvariant() + "_");
            Directory.CreateDirectory(args[2]);
            string sheet = stem + "compare.jpg";
            if (File.Exists(sheet)) throw new IOException("Output exists: " + sheet);
            if (args[0] == "--all")
                foreach (var tag in Photo.Tags)
                    if (File.Exists(stem + tag + ".jpg"))
                        throw new IOException("Output exists: " + tag);
            var timer = Stopwatch.StartNew();
            using (var full = Photo.Open(source))
            {
                Console.WriteLine("{0}x{1} {2} decoded in {3} ms", full.Width, full.Height,
                    Raw.Version ?? "JPEG", timer.ElapsedMilliseconds);
                using (var proof = Sheet.Make(full, source, strength, ev, grain))
                    Photo.Save(proof, sheet);
                Console.WriteLine(sheet);
                if (args[0] == "--all")
                    for (int i = 0; i < Photo.Tags.Length; i++)
                    {
                        string file = stem + Photo.Tags[i] + ".jpg";
                        using (var image = Photo.Apply(full, i, strength, ev, grain))
                            Photo.Save(image, file);
                        Console.WriteLine(file);
                    }
            }
            Console.WriteLine("Total: {0} ms", timer.ElapsedMilliseconds);
            return 0;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine(ex.Message);
            return 1;
        }
    }
}
