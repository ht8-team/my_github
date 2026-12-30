// Store the fitted image, not the composite. Slider motion only touches the
// visible pixels and never starts a second WIC decode.
struct PixelPlane {
    const BYTE* data=nullptr;
    int width=0,height=0,left=0,top=0;
    const BYTE* at(int x,int y) const {
        x-=left;y-=top;
        return x<0 || x>=width || y<0 || y>=height?nullptr:data+4*(y*width+x);
    }
};
PixelPlane fitPicture(Picture& picture,int w,int h,double scale) {
    if(!picture.present())return {};
    int width=std::clamp(int(picture.width*scale+0.5),1,w);
    int height=std::clamp(int(picture.height*scale+0.5),1,h);
    auto pixels=picture.pixels.data();
    if(width!=picture.width || height!=picture.height) {
        if(width!=picture.scaledWidth || height!=picture.scaledHeight) {
            picture.scaledWidth=picture.scaledHeight=0;
            picture.scaled.resize(size_t(width)*height*4);
            Gdiplus::Bitmap src(picture.width,picture.height,4*picture.width,PixelFormat32bppPARGB,pixels);
            Gdiplus::Bitmap dest(width,height,4*width,PixelFormat32bppPARGB,picture.scaled.data());
            Gdiplus::Graphics g(&dest);
            Gdiplus::ImageAttributes attrs;
            attrs.SetWrapMode(Gdiplus::WrapModeTileFlipXY);
            g.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
            if(g.DrawImage(&src,Gdiplus::Rect(0,0,width,height),0,0,picture.width,picture.height,
                           Gdiplus::UnitPixel,&attrs)!=Gdiplus::Ok)throw std::runtime_error("scale");
            picture.scaledWidth=width;picture.scaledHeight=height;
        }
        pixels=picture.scaled.data();
    }
    return {pixels,width,height,(w-width)/2,(h-height)/2};
}
std::wstring pictureSize(unsigned long long bytes) {
    if(bytes<1024)return displayCount(bytes)+L" B";
    if(bytes<1024*1024)return displayDecimal(bytes/1024.)+L" KiB";
    if(bytes<1024ULL*1024*1024)return displayDecimal(bytes/1048576.)+L" MiB";
    return displayDecimal(bytes/1073741824.)+L" GiB";
}
std::wstring sizeChange(unsigned long long before,unsigned long long after) {
    if(before==after)return L"文件大小未变";
    auto delta=after>before?after-before:before-after;
    auto change=std::wstring(after>before?L"增加 ":L"减少 ")+pictureSize(delta);
    if(!before)return change;
    double percent=100.*delta/before;
    auto value=percent<0.01?L"<"+displayDecimal(0.01):displayDecimal(percent);
    return change+L"   ("+value+L"%)";
}
std::wstring pictureInfo(const Picture& p) {
    return displayCount(p.width)+L" × "+displayCount(p.height)+L" px   ·   "+pictureSize(p.bytes);
}
int compositeChannel(const BYTE* p,int c,int bg) {
    return p?p[c]+((255-p[3])*bg+127)/255:bg;
}
DWORD compositePixel(const BYTE* a,const BYTE* b,int mode,int mix,int bg) {
    DWORD rgb=0;
    for(int c=0;c<3;++c) {
        int old=compositeChannel(a,c,bg),now=compositeChannel(b,c,bg);
        int value=mode==PIC_DIFF?std::abs(old-now):((1000-mix)*old+mix*now+500)/1000;
        rgb|=DWORD(std::clamp(value,0,255))<<(8*c);
    }
    return rgb;
}
void imageArea(HWND h,HDC dc,RECT area,Picture& a,Picture& b,int mode,COLORREF frame) {
    auto u=[&](int n){return px(h,n);};
    auto& review=imageReview;
    int width=std::max(a.width,b.width),height=std::max(a.height,b.height);
    if(!width || !height || area.right<=area.left || area.bottom<=area.top)return;
    double scale=std::min({1.,double(area.right-area.left)/width,double(area.bottom-area.top)/height});
    int w=std::max(1,int(width*scale+0.5)),ht=std::max(1,int(height*scale+0.5));
    int left=(area.left+area.right-w)/2,top=(area.top+area.bottom-ht)/2;
    if(mode!=PIC_TWO)review.bounds={left,top,left+w,top+ht};
    auto old=fitPicture(a,w,ht,scale),now=fitPicture(b,w,ht,scale);
    int grid=std::max(1,u(9)),cut=MulDiv(w,review.position,1000);
    int mix=mode==PIC_TWO?(a.present()?0:1000):review.position;
    std::vector<DWORD> pixels(size_t(w)*ht);
    for(int y=0;y<ht;++y)for(int x=0;x<w;++x) {
        int bg=((x/grid+y/grid)&1)?(dark?52:233):(dark?41:250);
        pixels[y*w+x]=compositePixel(old.at(x,y),now.at(x,y),mode,mode==PIC_SWIPE?(x<cut?0:1000):mix,bg);
    }
    BITMAPINFO info{};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-ht;
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
    fill(dc,{left-1,top-1,left+w+1,top+ht+1},frame);
    SetDIBitsToDevice(dc,left,top,w,ht,0,0,0,ht,pixels.data(),&info,DIB_RGB_COLORS);
    if(mode==PIC_SWIPE) {
        int x=left+cut,y=top+ht/2,r=u(12);
        fill(dc,{x-u(1),top-u(5),x+u(1),top+ht+u(5)},blue);
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::SolidBrush brush(rgb(blue));Gdiplus::Pen p(rgb(white),1.6f);
        g.FillEllipse(&brush,x-r,y-r,2*r,2*r);
        for(int side:{-1,1}) {
            g.DrawLine(&p,x+side*u(3),y-u(4),x+side*u(7),y);
            g.DrawLine(&p,x+side*u(3),y+u(4),x+side*u(7),y);
        }
    }
}
void paintPictures(HWND h,const DRAWITEMSTRUCT& d,ImageReview& review=imageReview) {
    auto& pair=review.pair;
    auto u=[&](int n){return px(h,n);};
    int w=d.rcItem.right,ht=d.rcItem.bottom;
    if(w<2 || ht<2)return;
    HDC dc=CreateCompatibleDC(d.hDC);
    auto bitmap=CreateCompatibleBitmap(d.hDC,w,ht);
    if(!dc || !bitmap) {
        if(dc)DeleteDC(dc);
        if(bitmap)DeleteObject(bitmap);
        return;
    }
    auto original=SelectObject(dc,bitmap);
    fill(dc,d.rcItem,surface);review.bounds={};
    auto red=dark?RGB(255,139,134):RGB(190,42,48),green=dark?RGB(101,210,135):RGB(20,120,57);
    auto center=[&](int x,int y,int width,const std::wstring& text,HFONT font,COLORREF color) {
        label(dc,{x,y,x+width,y+u(22)},text,font,color,DT_CENTER);
    };
    try {
        if(!pair.paired() || review.mode==PIC_TWO) {
            Picture empty;
            int room=(pair.paired()?w/2:w)-u(24);
            int cap=std::max(1,ht-u(pair.paired()?100:76));
            auto fitted=[&](const Picture& p) {
                return p.present()?std::min(p.height,MulDiv(std::max(1,room),p.height,p.width)):0;
            };
            int height=std::clamp(std::max(fitted(pair.before),fitted(pair.after)),1,cap);
            int top=(ht-height-u(pair.paired()?25:0))/2;
            int bottom=top+height;
            auto pane=[&](int x,int width,Picture& p,bool current) {
                if(!p.present())return;
                std::wstring title=current?(pair.paired()?L"新版":L"新增图片"):(pair.paired()?L"旧版":L"已删除图片");
                if(p.cachedLfs)title+=width<u(170)?L" · LFS":L"    ·    Git LFS 本地缓存";
                center(x,top-u(32),width,title,uiFonts(h).compactBold,current?green:red);
                imageArea(h,dc,{x+u(12),top,x+width-u(12),bottom},p,empty,PIC_TWO,current?green:red);
                auto info=pictureInfo(p);
                if(width<u(162))info=displayCount(p.width)+L" × "+displayCount(p.height);
                center(x,bottom+u(6),width,info,uiFonts(h).compactFont,muted);
            };
            if(pair.paired()) {
                pane(0,w/2,pair.before,false);pane(w/2,w-w/2,pair.after,true);
                int delta=pair.after.bytes-pair.before.bytes;
                center(0,bottom+u(32),w,sizeChange(pair.before.bytes,pair.after.bytes),uiFonts(h).compactBold,
                       delta>0?green:delta<0?red:muted);
            } else {
                pane(0,w,pair.before,false);pane(0,w,pair.after,true);
            }
        } else {
            auto value=displayCount((review.position+5)/10)+L"%";
            auto hint=review.mode==PIC_SWIPE?L"旧版    ←    "+value+L"    →    新版":
                      review.mode==PIC_BLEND?L"新版不透明度    "+value:L"相同像素显示为黑色";
            if(pair.before.cachedLfs || pair.after.cachedLfs)hint+=L"    ·    Git LFS";
            imageArea(h,dc,{u(18),u(35),w-u(18),ht-u(40)},pair.before,pair.after,review.mode,border());
            center(0,review.bounds.top-u(34),w,hint,uiFonts(h).compactFont,ink);
            center(0,review.bounds.bottom+u(11),w,pictureInfo(pair.before)+L"    →    "+pictureInfo(pair.after),uiFonts(h).compactFont,muted);
        }
    } catch(const std::exception&) {
        fill(dc,d.rcItem,surface);
        center(0,ht/2,w,L"无法缩放图片，请调整窗口大小",uiFonts(h).bodyFont,muted);
    }
    BitBlt(d.hDC,0,0,w,ht,dc,0,0,SRCCOPY);
    SelectObject(dc,original);DeleteObject(bitmap);DeleteDC(dc);
}
bool imageInput(HWND h,HWND item,UINT msg,WPARAM w,LPARAM l) {
    auto& review=imageReview;
    if(!review.sliding() || review.mode!=PIC_SWIPE || review.bounds.right<=review.bounds.left)return false;
    if(msg==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,IDC_SIZEWE));return true;}
    if(msg==WM_CANCELMODE && GetCapture()==item){ReleaseCapture();return true;}
    if(msg==WM_LBUTTONDOWN) {
        SetFocus(GetDlgItem(h,PIC_RANGE));
        SetCapture(item);
    } else if((msg!=WM_MOUSEMOVE && msg!=WM_LBUTTONUP) || GetCapture()!=item)return false;
    auto bounds=review.bounds;
    review.position=std::clamp(MulDiv(short(LOWORD(l))-bounds.left,1000,bounds.right-bounds.left),0,1000);
    send(h,PIC_RANGE,TBM_SETPOS,TRUE,review.position);
    if(msg==WM_LBUTTONUP)ReleaseCapture();
    InvalidateRect(item,nullptr,FALSE);return true;
}
