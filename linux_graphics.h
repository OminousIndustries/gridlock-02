#pragma once
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#define GL_TEXTURE_MAX_ANISOTROPY_EXT GL_TEXTURE_MAX_ANISOTROPY
#include <SDL2/SDL.h>
#include <cairo/cairo.h>
#include <cstring>
#include <cmath>

// Keep the game's bottom-left coordinate system. Cairo ARGB32 on little
// endian machines stores blue first, so swap red and blue when painting.
using CGContextRef = cairo_t*;
using CGColorSpaceRef = bool;
constexpr bool CGColorSpaceCreateDeviceGray(){return true;}
constexpr bool CGColorSpaceCreateDeviceRGB(){return false;}
inline void CGColorSpaceRelease(bool){}
enum {kCGImageAlphaNone,kCGImageAlphaPremultipliedLast};
inline cairo_t* CGBitmapContextCreate(unsigned char* p,int w,int h,int,int stride,bool gray,int){
  auto s=cairo_image_surface_create_for_data(p,gray?CAIRO_FORMAT_A8:CAIRO_FORMAT_ARGB32,w,h,stride);
  auto g=cairo_create(s);
  cairo_surface_destroy(s);
  cairo_translate(g,0,h);
  cairo_scale(g,1,-1);
  return g;
}
#define CGContextRelease cairo_destroy
#define CGContextSaveGState cairo_save
#define CGContextRestoreGState cairo_restore
#define CGContextTranslateCTM cairo_translate
#define CGContextScaleCTM cairo_scale
#define CGContextRotateCTM cairo_rotate
#define CGContextSetLineWidth cairo_set_line_width
#define CGContextSetLineCap cairo_set_line_cap
#define kCGLineCapRound CAIRO_LINE_CAP_ROUND
#define CGContextSetBlendMode cairo_set_operator
#define kCGBlendModeClear CAIRO_OPERATOR_CLEAR
#define CGContextMoveToPoint cairo_move_to
#define CGContextAddLineToPoint cairo_line_to
#define CGContextClosePath cairo_close_path
#define CGContextStrokePath cairo_stroke
#define CGContextFillPath cairo_fill
inline void CGContextSetRGBFillColor(cairo_t*g,double r,double green,double b,double a){
  cairo_set_source_rgba(g,b,green,r,a);
}
#define CGContextSetRGBStrokeColor CGContextSetRGBFillColor
inline void CGContextSetGrayFillColor(cairo_t*g,double v,double a){
  cairo_set_operator(g,v?CAIRO_OPERATOR_OVER:CAIRO_OPERATOR_CLEAR);
  cairo_set_source_rgba(g,1,1,1,a);
}
struct CGPoint{double x,y;};
struct CGSize{double width,height;};
struct CGRect{CGPoint origin; CGSize size;};
inline CGRect CGRectMake(double x,double y,double w,double h){return {{x,y},{w,h}};}
inline void rectPath(cairo_t*g,CGRect r){cairo_rectangle(g,r.origin.x,r.origin.y,r.size.width,r.size.height);}
inline void CGContextFillRect(cairo_t*g,CGRect r){rectPath(g,r);cairo_fill(g);}
inline void CGContextStrokeRect(cairo_t*g,CGRect r){rectPath(g,r);cairo_stroke(g);}
inline void CGContextClipToRect(cairo_t*g,CGRect r){rectPath(g,r);cairo_clip(g);}
inline void CGContextClearRect(cairo_t*g,CGRect r){
  cairo_save(g);cairo_set_operator(g,CAIRO_OPERATOR_CLEAR);CGContextFillRect(g,r);cairo_restore(g);
}
inline void ellipsePath(cairo_t*g,CGRect r){
  double x=r.size.width/2,y=r.size.height/2;
  if(!x||!y)return;
  cairo_save(g);cairo_translate(g,r.origin.x+x,r.origin.y+y);cairo_scale(g,x,y);
  cairo_arc(g,0,0,1,0,2*M_PI);cairo_restore(g);
}
inline void CGContextFillEllipseInRect(cairo_t*g,CGRect r){ellipsePath(g,r);cairo_fill(g);}
inline void CGContextStrokeEllipseInRect(cairo_t*g,CGRect r){ellipsePath(g,r);cairo_stroke(g);}
inline void CGContextAddQuadCurveToPoint(cairo_t*g,double x,double y,double u,double v){
  double a,b;cairo_get_current_point(g,&a,&b);
  cairo_curve_to(g,(a+2*x)/3,(b+2*y)/3,(u+2*x)/3,(v+2*y)/3,u,v);
}

inline void linuxFont(cairo_t*g,const char* name,double size){
  bool mono=strstr(name,"Menlo"), script=strstr(name,"Brush")||strstr(name,"Marker")||strstr(name,"Chalk");
  bool serif=strstr(name,"Copper")||strstr(name,"Rockwell");
  cairo_select_font_face(g,mono?"monospace":serif?"serif":"sans-serif",
    script?CAIRO_FONT_SLANT_ITALIC:CAIRO_FONT_SLANT_NORMAL,CAIRO_FONT_WEIGHT_BOLD);
  double width=strstr(name,"Condensed")||strstr(name,"Impact")?.72:1.;
  cairo_matrix_t m;
  cairo_matrix_init_scale(&m,width*size,-size);
  cairo_set_font_matrix(g,&m);
}
inline cairo_text_extents_t metrics(cairo_t*g,const char*s){
  cairo_text_extents_t b;cairo_text_extents(g,s,&b);return b;
}
using CFStringRef=const char*;
#define CFStringCreateWithCString(a,b,c) (b)
inline void CFRelease(const char*){}
struct LinuxFace{const char*name;double size;cairo_t*measure;};
using CTFontRef=LinuxFace*;
inline CTFontRef CTFontCreateWithName(const char*n,double size,void*){
  auto s=cairo_image_surface_create(CAIRO_FORMAT_A8,1,1);
  auto g=cairo_create(s);cairo_surface_destroy(s);linuxFont(g,n,size);
  return new LinuxFace{n,size,g};
}
inline void CFRelease(CTFontRef f){cairo_destroy(f->measure);delete f;}
inline double CTFontGetCapHeight(CTFontRef f){return metrics(f->measure,"H").height;}
using UniChar=unsigned short;
struct CGGlyph{char s[2];cairo_text_extents_t b;};
constexpr int kCTFontOrientationHorizontal=0;
inline void CTFontGetGlyphsForCharacters(CTFontRef f,UniChar*u,CGGlyph*q,int){
  q->s[0]=char(*u);q->s[1]=0;q->b=metrics(f->measure,q->s);
}
inline void CTFontGetBoundingRectsForGlyphs(CTFontRef,int,CGGlyph*q,CGRect*b,int){
  auto t=q->b;*b=CGRectMake(t.x_bearing,t.y_bearing,t.width,t.height);
}
inline void CTFontGetAdvancesForGlyphs(CTFontRef,int,CGGlyph*q,CGSize*a,int){a->width=q->b.x_advance;}
inline void CTFontDrawGlyphs(CTFontRef f,const CGGlyph*q,const CGPoint*p,int,cairo_t*g){
  linuxFont(g,f->name,f->size);cairo_move_to(g,p->x,p->y);cairo_show_text(g,q->s);
}
