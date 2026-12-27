import unittest
from mvd_layout import flip_vp6, packets, sample, visible


class Layout(unittest.TestCase):
    def test_tiled(self):
        # Build tiles sequentially from raster rows, independent of tile().
        src = bytearray()
        expected = bytearray()
        for plane, height in enumerate((1088, 544)):
            rows = [bytes((x + 3*y + plane*53) % 251 for x in range(1920))
                    for y in range(height)]
            expected.extend(b"".join(rows[:540 if plane else 1080]))
            for y in range(0, height, 4):
                for x in range(0, 1920, 8):
                    for row in rows[y:y+4]:
                        src.extend(row[x:x+8])
        self.assertEqual(visible(src), expected)
        for width in (400, 800):
            for j in range(224):
                for i in range(width):
                    x = int((i + 0.5) * 960 / width) * 2
                    y = int((j + 0.5) * 1080 / 224)
                    c = 1920 * (1080 + y // 2) + x
                    want = (expected[y*1920+x+1], expected[c], expected[c+1])
                    if sample(src, i, j, width) != want:
                        self.fail((width, i, j))

    def test_flip(self):
        data = b"".join(bytes([i % 251])*320 for i in range(360))
        flipped = flip_vp6(data * 2)
        self.assertEqual(flipped[0], 239)
        self.assertEqual(flipped[240*320], 359 % 251)
        self.assertEqual(flip_vp6(flipped), data * 2)

    def test_packets(self):
        web = b"RIFF"+(16).to_bytes(4,"little")+b"WEBPVP8 "+(3).to_bytes(4,"little")+b"abc\0"
        self.assertEqual(list(packets(web)), [b"abc"])
        ivf = b"DKIF\0\0\x20\0VP80"+bytes(20)+((3).to_bytes(4,"little")+bytes(8)+b"abc")*2
        self.assertEqual(list(packets(ivf)), [b"abc", b"abc"])
        for bad in (ivf[:-1], web[:-1], web.replace(b"VP8 ", b"VP8L")):
            with self.assertRaises(ValueError):
                list(packets(bad))


if __name__ == "__main__":
    unittest.main()
