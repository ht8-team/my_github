// DirectWrite shapes the whole sequence, including skin tone and joiners.
// Rasterize to a transparent tile so GDI keeps the list's clipping, scrolling,
// selection backgrounds and PrintWindow behavior. Only the UI thread draws.
struct EmojiTiles {
    struct Tile {
        std::wstring glyph;
        int size=0;
        COLORREF color=0;
        HBITMAP bitmap=nullptr;
        ~Tile(){if(bitmap)DeleteObject(bitmap);}
        Tile()=default;
        Tile(const Tile&)=delete;
        Tile& operator=(const Tile&)=delete;
    };
    std::vector<std::unique_ptr<Tile>> tiles;
    size_t replace=0;
    static HBITMAP render(std::wstring_view glyph,int size,COLORREF color) {
        using Microsoft::WRL::ComPtr;
        ComPtr<IWICImagingFactory> imaging;
        ComPtr<IWICBitmap> image;
        ComPtr<IDWriteFactory> fonts;
        ComPtr<IDWriteTextFormat> format;
        ComPtr<IDWriteTextLayout> layout;
        ComPtr<ID2D1Factory> drawing;
        ComPtr<ID2D1RenderTarget> target;
        ComPtr<ID2D1SolidColorBrush> brush;
        const auto properties=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
        const auto foreground=D2D1::ColorF(GetRValue(color)/255.f,GetGValue(color)/255.f,GetBValue(color)/255.f);
        if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,
                IID_PPV_ARGS(imaging.GetAddressOf()))) ||
           FAILED(imaging->CreateBitmap(size,size,GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,image.GetAddressOf())) ||
           FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,drawing.GetAddressOf())) ||
           FAILED(drawing->CreateWicBitmapRenderTarget(image.Get(),properties,target.GetAddressOf())) ||
           FAILED(target->CreateSolidColorBrush(foreground,brush.GetAddressOf())) ||
           FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
                reinterpret_cast<IUnknown**>(fonts.GetAddressOf()))) ||
           FAILED(fonts->CreateTextFormat(L"Segoe UI Emoji",nullptr,DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size*0.82f,L"en-US",format.GetAddressOf())) ||
           FAILED(format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP)) ||
           FAILED(format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER)) ||
           FAILED(format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER)) ||
           FAILED(fonts->CreateTextLayout(glyph.data(),UINT32(glyph.size()),format.Get(),float(size),float(size),
                layout.GetAddressOf())))return nullptr;
        DWRITE_TEXT_METRICS metrics{};
        if(FAILED(layout->GetMetrics(&metrics)) || metrics.width<=0)return nullptr;
        if(metrics.width>size) {
            DWRITE_TEXT_RANGE range{0,UINT32(glyph.size())};
            if(FAILED(layout->SetFontSize(size*0.82f*size/metrics.width,range)))return nullptr;
        }
        target->BeginDraw();
        target->Clear(D2D1::ColorF(0.f,0.f,0.f,0.f));
        target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        target->DrawTextLayout(D2D1::Point2F(),layout.Get(),brush.Get(),D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
        if(FAILED(target->EndDraw()))return nullptr;
        target.Reset();
        BITMAPINFO info{};
        info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth=size;info.bmiHeader.biHeight=-size;
        info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
        void* pixels=nullptr;
        auto bitmap=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
        if(!bitmap)return nullptr;
        if(FAILED(image->CopyPixels(nullptr,size*4,size*size*4,static_cast<BYTE*>(pixels)))) {
            DeleteObject(bitmap);return nullptr;
        }
        return bitmap;
    }
    HBITMAP find(std::wstring_view glyph,int size,COLORREF color) {
        if(size<6 || size>96 || glyph.empty() || glyph.size()>32)return nullptr;
        for(auto& tile:tiles)
            if(tile->size==size && tile->color==color && tile->glyph==glyph)return tile->bitmap;
        auto tile=std::make_unique<Tile>();
        tile->glyph=glyph;tile->size=size;tile->color=color;
        auto bitmap=tile->bitmap=render(glyph,size,color);
        if(tiles.size()<96)tiles.push_back(std::move(tile));
        else {tiles[replace]=std::move(tile);replace=(replace+1)%tiles.size();}
        return bitmap;
    }
    void draw(HWND h,HDC dc,RECT box,std::wstring_view glyph,COLORREF color) {
        if(!RectVisible(dc,&box))return;
        int size=int(std::min(box.right-box.left,box.bottom-box.top));
        if(auto bitmap=find(glyph,size,color)) {
            if(auto source=CreateCompatibleDC(dc)) {
                auto old=SelectObject(source,bitmap);
                int x=(box.left+box.right-size)/2,y=(box.top+box.bottom-size)/2;
                bool ok=GdiAlphaBlend(dc,x,y,size,size,source,0,0,size,size,{AC_SRC_OVER,0,255,AC_SRC_ALPHA})!=FALSE;
                SelectObject(source,old);DeleteDC(source);
                if(ok)return;
            }
        }
        auto saved=SaveDC(dc);
        SelectObject(dc,uiFonts(h).emojiFont);SetTextColor(dc,color);SetBkMode(dc,TRANSPARENT);
        DrawTextW(dc,glyph.data(),int(glyph.size()),&box,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_NOPREFIX);
        RestoreDC(dc,saved);
    }
} emojiTiles;
