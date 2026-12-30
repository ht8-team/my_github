// WIC runs on the Git preview worker. Only owned premultiplied pixels cross
// back to the UI, so a repaint never opens the repository or invokes a codec.
struct Picture {
    int width=0,height=0,bytes=0;
    bool cachedLfs=false;
    std::vector<BYTE> pixels;
    std::vector<BYTE> scaled;
    int scaledWidth=0,scaledHeight=0;
    bool present() const {return !pixels.empty();}
    static bool allowed(UINT w,UINT h) {
        return w && h && w<=8192 && h<=8192 && w*h<=12000000;
    }
    bool decode(IWICImagingFactory* factory,std::vector<unsigned char>& input) {
        using Microsoft::WRL::ComPtr;
        if(input.empty())return true;
        bytes=int(input.size());
        ComPtr<IWICStream> stream;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> format;
        UINT w=0,h=0;
        if(FAILED(factory->CreateStream(stream.GetAddressOf())) ||
           FAILED(stream->InitializeFromMemory(input.data(),DWORD(bytes))) ||
           FAILED(factory->CreateDecoderFromStream(stream.Get(),&GUID_VendorMicrosoft,
                                                   WICDecodeMetadataCacheOnDemand,decoder.GetAddressOf())) ||
           FAILED(decoder->GetFrame(0,frame.GetAddressOf())) ||
           FAILED(frame->GetSize(&w,&h)) || !allowed(w,h) ||
           FAILED(factory->CreateFormatConverter(format.GetAddressOf())) ||
           FAILED(format->Initialize(frame.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,
                                    nullptr,0,WICBitmapPaletteTypeCustom)))return false;
        pixels.resize(w*h*4);
        if(FAILED(format->CopyPixels(nullptr,w*4,UINT(pixels.size()),pixels.data())))return false;
        width=int(w);height=int(h);return true;
    }
};
struct Pictures {
    Picture before,after;
    bool paired() const {return before.present() && after.present();}
    bool ready() const {return before.present() || after.present();}
    bool decode(mygh::ImageDiff& raw) {
        before.cachedLfs=raw.cachedBefore;after.cachedLfs=raw.cachedAfter;
        if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return false;
        struct Apartment {~Apartment(){CoUninitialize();}} apartment;
        Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
        return SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,
                                         IID_PPV_ARGS(factory.GetAddressOf()))) &&
               before.decode(factory.Get(),raw.before) && after.decode(factory.Get(),raw.after);
    }
};
struct ModulePreview {
    Json data;
    bool ready() const {return data.is_object();}
    void layout(HWND h,int x=0,int y=0,int width=0,int height=0,bool mainWindow=true) const;
    void draw(HWND h,const DRAWITEMSTRUCT& d) const;
    void command(HWND h,int id,int status) const;
};
struct BinaryPreview {
    Json data;
    std::wstring sizeLabel(const char* key) const;
    bool ready() const {return data.is_object();}
    void layout(HWND h,int x=0,int y=0,int width=0,int height=0,bool active=true) const;
    void draw(HWND h,const DRAWITEMSTRUCT& d) const;
    void command(HWND h,int id,int status) const;
};
struct ImageReview {
    BinaryPreview binary;
    bool ready() const {return pair.ready() || module.ready() || binary.ready();}
    void metadata(const Json& result) {
        module.data=result.value("module",Json(nullptr));
        binary.data=result.value("binary",Json(nullptr));
    }
    ModulePreview module;
    Pictures pair;
    int mode=PIC_TWO,position=500;
    RECT bounds{};
    bool sliding() const {return pair.paired() && (mode==PIC_SWIPE || mode==PIC_BLEND);}
    void replace(HWND h,Pictures next={}) {
        auto view=GetDlgItem(h,PIC_VIEW);
        if(view && GetCapture()==view)ReleaseCapture();
        module.data=nullptr;
        binary.data=nullptr;
        pair=std::move(next);
        bounds={};
        position=500;
        send(h,PIC_RANGE,TBM_SETPOS,TRUE,position);
        if(view)InvalidateRect(view,nullptr,FALSE);
    }
} imageReview;
