// Many pictures on one: sheet OUT.jpg COLUMNS WIDTH x0 y0 x1 y1 FILE...   (the part x0..x1, y0..y1 of each, 0..1 from the top left)
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <cstdlib>
#include <cstring>
static CFURLRef url(const char *p) { return CFURLCreateFromFileSystemRepresentation(nullptr, (const UInt8 *)p, (CFIndex)strlen(p), false); }
int main(int n, char **a) {
  if (n < 9) return 1;
  const int cols = atoi(a[2]), w = atoi(a[3]), k = n - 8, rows = (k + cols - 1) / cols;
  const double x0 = atof(a[4]), y0 = atof(a[5]), x1 = atof(a[6]), y1 = atof(a[7]);
  CGContextRef c = nullptr;
  int h = 0;
  for (int i = 0; i < k; i++) {
    CGImageSourceRef s = CGImageSourceCreateWithURL(url(a[8 + i]), nullptr);
    CGImageRef m = s ? CGImageSourceCreateImageAtIndex(s, 0, nullptr) : nullptr;
    if (!m) continue;
    const double W = CGImageGetWidth(m), H = CGImageGetHeight(m);
    CGImageRef q = CGImageCreateWithImageInRect(m, CGRectMake(x0 * W, y0 * H, (x1 - x0) * W, (y1 - y0) * H));
    if (!c) {
      h = (int)(w * CGImageGetHeight(q) / CGImageGetWidth(q));
      c = CGBitmapContextCreate(nullptr, w * cols, h * rows, 8, 0, CGColorSpaceCreateWithName(kCGColorSpaceSRGB), kCGImageAlphaNoneSkipLast);
      CGContextSetInterpolationQuality(c, kCGInterpolationHigh);
    }
    CGContextDrawImage(c, CGRectMake(i % cols * w, (rows - 1 - i / cols) * h, w - 2, h - 2), q);
  }
  if (!c) return 2;
  CGImageDestinationRef d = CGImageDestinationCreateWithURL(url(a[1]), CFSTR("public.jpeg"), 1, nullptr);
  CGImageDestinationAddImage(d, CGBitmapContextCreateImage(c), nullptr);
  return !CGImageDestinationFinalize(d);
}
