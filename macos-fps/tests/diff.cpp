// diff DIR_A DIR_B OUT.jpg name...   prints how far pictures of the same name differ and puts them side by side (A left, B right, difference x4)
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
typedef std::vector<uint8_t> Px;
static CFURLRef url(const std::string &s) { return CFURLCreateFromFileSystemRepresentation(nullptr, (const UInt8 *)s.c_str(), s.size(), false); }
static CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
static CGContextRef ctx(Px &p, int w, int h) { p.assign((size_t)w * h * 4, 0); return CGBitmapContextCreate(p.data(), w, h, 8, (size_t)w * 4, cs, kCGImageAlphaNoneSkipLast); }
static CGImageRef load(const std::string &s) {
  CGImageSourceRef src = CGImageSourceCreateWithURL(url(s), nullptr);
  CGImageRef im = src ? CGImageSourceCreateImageAtIndex(src, 0, nullptr) : nullptr;
  if (!im) fprintf(stderr, "cannot read %s\n", s.c_str()), exit(1);
  return im;
}
int main(int n, char **a) {
  if (n < 5) return 1;
  const int W = 700, rows = n - 4;
  int H = 0;
  Px out;
  CGContextRef o = nullptr;
  for (int k = 0; k < rows; k++) {
    CGImageRef im[2] = {load(std::string(a[1]) + "/" + a[4 + k] + ".png"), load(std::string(a[2]) + "/" + a[4 + k] + ".png")};
    const int w = (int)CGImageGetWidth(im[0]), h = (int)CGImageGetHeight(im[0]);
    if (!o) H = W * h / w, o = ctx(out, W * 3, H * rows);
    Px p[2], d;
    for (int i = 0; i < 2; i++) CGContextDrawImage(ctx(p[i], w, h), CGRectMake(0, 0, w, h), im[i]);
    CGContextRef dc = ctx(d, w, h);
    double sum = 0;
    long far = 0;
    for (size_t i = 0; i < p[0].size(); i += 4) {
      int m = 0;
      for (int c = 0; c < 3; c++) {
        const int e = abs(p[0][i + c] - p[1][i + c]);
        sum += e;
        m = std::max(m, e);
        d[i + c] = (uint8_t)std::min(255, e * 4);
      }
      far += m > 16;
    }
    printf("%-12s mean %.2f of 255, %.2f%% of pixels off by more than 16\n", a[4 + k], sum / (w * h * 3.), 100. * far / (w * h));
    CGImageRef all[3] = {im[0], im[1], CGBitmapContextCreateImage(dc)};
    for (int i = 0; i < 3; i++) CGContextDrawImage(o, CGRectMake(i * W, (rows - 1 - k) * H, W, H), all[i]);
  }
  CGImageDestinationRef f = CGImageDestinationCreateWithURL(url(a[3]), CFSTR("public.jpeg"), 1, nullptr);
  CGImageDestinationAddImage(f, CGBitmapContextCreateImage(o), nullptr);
  return CGImageDestinationFinalize(f) ? 0 : 1;
}
