using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

// RCX versions 1 and 4, using the game's little-endian Windows layout.
public sealed class RcxArchive
{
    const int HeaderSize = 12, RecordSize = 296, NameSize = 256;
    const uint Magic = 0xB00B5EC6;
    readonly byte[] source;
    readonly int start;
    readonly bool padded;
    readonly Entry[] entries;

    struct Entry
    {
        public bool Directory;
        public int Offset, Stored, Unpacked;
        public int Size { get { return Unpacked == 0 ? Stored : Unpacked; } }
    }

    static int Fields(int index)
    {
        return HeaderSize + index * RecordSize + NameSize;
    }

    int Align(int size)
    {
        return padded ? checked(size + 3) & ~3 : size;
    }

    static void Put(byte[] bytes, int pos, int value)
    {
        Buffer.BlockCopy(BitConverter.GetBytes(value), 0, bytes, pos, 4);
    }

    public RcxArchive(byte[] bytes)
    {
        if (bytes == null || bytes.Length < HeaderSize)
            throw new InvalidDataException("Missing RCX header.");
        source = bytes;
        int version = BitConverter.ToInt32(bytes, 4);
        if (BitConverter.ToUInt32(bytes, 0) != Magic || (version != 1 && version != 4))
            throw new InvalidDataException("Unsupported RCX header.");
        padded = version == 4;
        int count = BitConverter.ToInt32(bytes, 8);
        if (count <= 0 || count > (bytes.Length - HeaderSize) / RecordSize)
            throw new InvalidDataException("Truncated RCX table.");
        start = HeaderSize + count * RecordSize;
        entries = new Entry[count];
        int physical = start, logical = start;
        for (int i = 0; i < count; ++i)
        {
            int p = Fields(i);
            int parent = BitConverter.ToInt32(bytes, p);
            int kind = BitConverter.ToInt32(bytes, p + 4);
            Entry e = new Entry {
                Directory = kind == 5,
                Unpacked = BitConverter.ToInt32(bytes, p + 8),
                Stored = BitConverter.ToInt32(bytes, p + 12),
                Offset = BitConverter.ToInt32(bytes, p + 16)
            };
            if (BitConverter.ToInt32(bytes, p + 20) != i || (kind != 5 && kind != 6))
                throw new InvalidDataException("Bad RCX record " + i);
            if (e.Directory)
            {
                // Directory offsets are measured in the fully decoded archive.
                if (e.Offset != logical || e.Unpacked != 0 || e.Stored != 0)
                    throw new InvalidDataException("Bad RCX directory " + i);
            }
            else
            {
                if (parent < 0 || parent >= i || !entries[parent].Directory)
                    throw new InvalidDataException("Bad parent for RCX entry " + i);
                if (e.Stored <= 0 || e.Unpacked < 0 || e.Offset != physical ||
                    e.Stored > bytes.Length - physical)
                    throw new InvalidDataException("Bad RCX payload " + i);
                physical = checked(physical + Align(e.Stored));
                logical = checked(logical + Align(e.Size));
            }
            entries[i] = e;
        }
        if (physical != bytes.Length)
            throw new InvalidDataException("Unexpected RCX file size.");
    }

    Entry FileEntry(int index)
    {
        if (index < 0 || index >= entries.Length || entries[index].Directory)
            throw new InvalidDataException("Invalid RCX file index " + index);
        return entries[index];
    }

    public byte[] Read(int index)
    {
        Entry e = FileEntry(index);
        if (e.Unpacked != 0) return Unpack(e);
        byte[] raw = new byte[e.Stored];
        Buffer.BlockCopy(source, e.Offset, raw, 0, e.Stored);
        return raw;
    }

    // Headerless RefPack. A four-byte command can expand to at most 1028 bytes.
    byte[] Unpack(Entry e)
    {
        if (e.Unpacked > 257L * e.Stored)
            throw new InvalidDataException("Impossible RCX decoded size.");
        byte[] output = new byte[e.Unpacked];
        int p = e.Offset, end = p + e.Stored, written = 0;
        while (p < end)
        {
            int tag = source[p++];
            if (tag >= 252)
            {
                int tail = tag & 3;
                if (end - p != tail || output.Length - written != tail)
                    throw new InvalidDataException("RCX terminal size mismatch.");
                Buffer.BlockCopy(source, p, output, written, tail);
                return output;
            }
            int need = tag < 128 ? 1 : tag < 192 ? 2 : tag < 224 ? 3 : 0;
            if (need > end - p)
                throw new InvalidDataException("Incomplete RCX command.");
            int count, length, distance;
            if (tag < 128)
            {
                count = tag & 3;
                length = ((tag & 28) >> 2) + 3;
                distance = ((tag & 96) << 3) + source[p] + 1;
            }
            else if (tag < 192)
            {
                count = source[p] >> 6;
                length = (tag & 63) + 4;
                distance = ((source[p] & 63) << 8) + source[p + 1] + 1;
            }
            else if (tag < 224)
            {
                count = tag & 3;
                length = ((tag & 12) << 6) + source[p + 2] + 5;
                distance = ((tag & 16) << 12) + (source[p] << 8) + source[p + 1] + 1;
            }
            else
            {
                count = (tag - 223) * 4;
                length = distance = 0;
            }
            p += need;
            if (count > end - p || count + length > output.Length - written)
                throw new InvalidDataException("RCX command exceeds file bounds.");
            if (count != 0)
            {
                Buffer.BlockCopy(source, p, output, written, count);
                p += count;
                written += count;
            }
            if (distance > written)
                throw new InvalidDataException("Invalid RCX reference.");
            // Copy forward so repeated runs can consume newly written bytes.
            for (int k = 0; k < length; ++k)
            {
                output[written] = output[written - distance];
                ++written;
            }
        }
        throw new InvalidDataException("Missing RCX end marker.");
    }

    public byte[] Build(Dictionary<int, byte[]> replacements)
    {
        if (replacements == null) throw new ArgumentNullException("replacements");
        long length = source.Length;
        foreach (KeyValuePair<int, byte[]> item in replacements)
        {
            Entry old = FileEntry(item.Key);
            if (item.Value == null || item.Value.Length == 0)
                throw new InvalidDataException("Expected a nonempty decoded RCX replacement.");
            length += Align(item.Value.Length) - Align(old.Stored);
        }
        byte[] output = new byte[checked((int)length)];
        Buffer.BlockCopy(source, 0, output, 0, start);
        int physical = start, logical = start;
        for (int i = 0; i < entries.Length; ++i)
        {
            Entry e = entries[i];
            int p = Fields(i);
            Put(output, p + 16, e.Directory ? logical : physical);
            if (e.Directory) continue;
            byte[] replacement;
            if (replacements.TryGetValue(i, out replacement))
            {
                // A zero unpacked length denotes raw storage. New padding stays zero.
                Put(output, p + 8, 0);
                Put(output, p + 12, replacement.Length);
                Buffer.BlockCopy(replacement, 0, output, physical, replacement.Length);
                int size = Align(replacement.Length);
                physical += size;
                logical = checked(logical + size);
            }
            else
            {
                // Keep both compressed bytes and original alignment padding intact.
                int size = Align(e.Stored);
                Buffer.BlockCopy(source, e.Offset, output, physical, size);
                physical += size;
                logical = checked(logical + Align(e.Size));
            }
        }
        RcxArchive rebuilt = new RcxArchive(output);
        foreach (KeyValuePair<int, byte[]> item in replacements)
        {
            byte[] actual = rebuilt.Read(item.Key);
            if (actual.Length != item.Value.Length)
                throw new InvalidDataException("RCX length mismatch at " + item.Key);
            for (int j = 0; j < actual.Length; ++j)
                if (actual[j] != item.Value[j])
                    throw new InvalidDataException("RCX readback failed at " + item.Key);
        }
        return output;
    }

    public static byte[] ExtendCamera(byte[] config)
    {
        if (config == null || config.Length < 12 || Encoding.ASCII.GetString(config, 0, 4) != "TCFG")
            throw new InvalidDataException("Missing config header.");
        int p = 12, field = -1;
        const int Record = 628;
        const string Camera = "scenecamera.obj";
        while (p < config.Length)
        {
            if (config.Length - p < 8)
                throw new InvalidDataException("Truncated config chunk header.");
            string tag = Encoding.ASCII.GetString(config, p, 4);
            int size = BitConverter.ToInt32(config, p + 4);
            p += 8;
            if (size < 0 || size > config.Length - p)
                throw new InvalidDataException("Truncated config chunk.");
            if (tag == "CAMP")
            {
                if (size % Record != 0)
                    throw new InvalidDataException("Unknown camera record layout.");
                for (int r = p; r < p + size; r += Record)
                {
                    if (config[r + Camera.Length] == 0 &&
                        String.Equals(Encoding.ASCII.GetString(config, r, Camera.Length),
                                      Camera, StringComparison.OrdinalIgnoreCase))
                    {
                        if (field >= 0)
                            throw new InvalidDataException("Multiple scene cameras.");
                        field = r + 612;
                    }
                }
            }
            p += size;
        }
        if (field < 0) throw new InvalidDataException("Missing scene camera.");
        float distance = BitConverter.ToSingle(config, field);
        if (!(distance >= 350 && distance <= 800))
            throw new InvalidDataException("Unexpected original camera range.");
        byte[] output = (byte[])config.Clone();
        Buffer.BlockCopy(BitConverter.GetBytes(2.0f * distance), 0, output, field, 4);
        return output;
    }
}
