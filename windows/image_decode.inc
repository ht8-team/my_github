// WIC runs on the Git preview worker. Only owned premultiplied pixels cross
// back to the UI, so a repaint never opens the repository or invokes a codec.
struct Picture {
    int width=0,height=0,bytes=0;
    std::vector<BYTE> pixels;
    std::vector<BYTE> scaled;
    int scaledWidth=0,scaledHeight=0;
    bool present() const {return !pixels.empty();}
    bool decode(IWICImagingFactory* factory,std::vector<unsigned char>& input) {
        using Microsoft::WRL::ComPtr;
        if(input.empty())return true;
        bytes=int(input.size());
        ComPtr<IWICStream> stream;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> format;
        auto& codec=input[0]==0x89?CLSID_WICPngDecoder:input[0]==0xff?CLSID_WICJpegDecoder:
            input[0]=='G'?CLSID_WICGifDecoder:input[0]=='B'?CLSID_WICBmpDecoder:
            input[0]==0?CLSID_WICIcoDecoder:CLSID_WICTiffDecoder;
        UINT w=0,h=0;
        if(FAILED(factory->CreateStream(stream.GetAddressOf())) ||
           FAILED(stream->InitializeFromMemory(input.data(),DWORD(bytes))) ||
           FAILED(CoCreateInstance(codec,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(decoder.GetAddressOf()))) ||
           FAILED(decoder->Initialize(stream.Get(),WICDecodeMetadataCacheOnDemand)) ||
           FAILED(decoder->GetFrame(0,frame.GetAddressOf())) ||
           FAILED(frame->GetSize(&w,&h)) || !w || !h || w>8192 || h>8192 || w*h>12*1024*1024 ||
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
        if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return false;
        struct Apartment {~Apartment(){CoUninitialize();}} apartment;
        Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
        return SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,
                                         IID_PPV_ARGS(factory.GetAddressOf()))) &&
               before.decode(factory.Get(),raw.before) && after.decode(factory.Get(),raw.after);
    }
};
struct ImageReview {
    Pictures pair;
    int mode=PIC_TWO,position=500;
    RECT bounds{};
    bool sliding() const {return pair.paired() && (mode==PIC_SWIPE || mode==PIC_BLEND);}
    void replace(HWND h,Pictures next={}) {
        auto view=GetDlgItem(h,PIC_VIEW);
        if(view && GetCapture()==view)ReleaseCapture();
        pair=std::move(next);
        bounds={};
        position=500;
        send(h,PIC_RANGE,TBM_SETPOS,TRUE,position);
        if(view)InvalidateRect(view,nullptr,FALSE);
    }
} imageReview;
