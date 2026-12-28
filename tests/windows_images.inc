// Exercise the actual encoders and WIC on the Windows runner. These in-memory
// streams never become part of the distributed application.
int imageCodecs() {
    if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 229;
    struct Apartment {~Apartment(){CoUninitialize();}} apartment;
    if(Picture::allowed(0,1) || Picture::allowed(8193,1) || Picture::allowed(1,8193) ||
       Picture::allowed(4000,3001) || !Picture::allowed(4000,3000))return 219;
    if(sizeChange(9000,8967)!=L"减少 33 B   (0.37%)" || sizeChange(20000,20001).find(L"<0.01%")==std::wstring::npos ||
       sizeChange(901,901)!=L"文件大小未变")return 230;
    Gdiplus::Bitmap square(32,32,PixelFormat32bppARGB);
    { Gdiplus::Graphics g(&square);g.Clear(Gdiplus::Color(32,180,72)); }
    auto checkFrame=[](mygh::ImageDiff& input) {
        Pictures decoded;
        return decoded.decode(input) && decoded.after.width==32 && decoded.after.height==32 &&
               !decoded.before.present() && decoded.after.pixels[3]==255;
    };
    for(int id:{0,1,2,5,6}) {
        CLSID codec{DWORD(0x557cf400+id),0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        Microsoft::WRL::ComPtr<IStream> stream;
        STATSTG status{};
        if(FAILED(CreateStreamOnHGlobal(nullptr,TRUE,stream.GetAddressOf())) ||
           square.Save(stream.Get(),&codec,nullptr)!=Gdiplus::Ok ||
           FAILED(stream->Stat(&status,STATFLAG_NONAME)) || !status.cbSize.QuadPart ||
           status.cbSize.QuadPart>65535 || FAILED(stream->Seek({},STREAM_SEEK_SET,nullptr)))return 220;
        mygh::ImageDiff raw;
        auto length=status.cbSize.LowPart;
        raw.after.resize(length);
        ULONG count=0;
        if(FAILED(stream->Read(raw.after.data(),length,&count)) || count!=length || !checkFrame(raw))return 221+id;
        if(id==6) {
            // A one-entry Windows icon with an embedded PNG frame.
            std::vector<BYTE> icon{0,0,1,0,1,0,32,32,0,0,1,0,32,0,BYTE(length),BYTE(length>>8),0,0,22,0,0,0};
            icon.insert(icon.end(),raw.after.begin(),raw.after.end());
            raw.after=std::move(icon);
            if(!checkFrame(raw))return 228;
        }
    }
    return 0;
}

// Draw local PNG fixtures with a transparent border, crisp regions for pixel
// assertions, and smaller details that exercise downsampling on a narrow pane.
bool writeLandscape(const std::filesystem::path& file,bool evening) {
    using namespace Gdiplus;
    Bitmap image(360,228,PixelFormat32bppPARGB);
    {
        Graphics g(&image);
        g.Clear(Color(0,0,0,0));g.SetSmoothingMode(SmoothingModeAntiAlias);
        GraphicsPath outline;
        outline.AddArc(9,9,34,34,180.f,90.f);outline.AddArc(317,9,34,34,270.f,90.f);
        outline.AddArc(317,185,34,34,0.f,90.f);outline.AddArc(9,185,34,34,90.f,90.f);outline.CloseFigure();
        g.SetClip(&outline);
        SolidBrush sky(evening?Color(238,137,111):Color(82,176,219));
        g.FillRectangle(&sky,0,0,360,228);
        SolidBrush sun(Color(255,231,157)),cloud(Color(210,255,255,250));
        g.FillEllipse(&sun,evening?240:65,evening?55:26,54,54);
        auto bank=[&](int x,int y) {
            g.FillEllipse(&cloud,x,y,53,8);g.FillEllipse(&cloud,x+12,y-6,18,13);
            g.FillEllipse(&cloud,x+23,y-9,15,16);
        };
        bank(evening?57:268,52);bank(evening?134:31,90);
        auto polygon=[&](Color color,std::initializer_list<Point> points){
            SolidBrush brush(color);g.FillPolygon(&brush,points.begin(),int(points.size()));
        };
        polygon(evening?Color(162,87,119):Color(86,140,183),
            {{0,96},{48,120},{109,72},{183,125},{244,90},{300,118},{362,60},{362,158},{0,158}});
        polygon(evening?Color(103,65,116):Color(41,102,142),
            {{0,136},{52,101},{99,126},{189,65},{278,129},{322,88},{360,126},{360,170},{0,170}});
        polygon(Color(255,246,220),{{150,91},{189,65},{228,93},{194,84},{184,95},{173,84}});
        SolidBrush lake(evening?Color(222,119,107):Color(72,177,189));
        g.FillRectangle(&lake,0,148,360,80);
        Pen water(Color(215,255,233,184),2.f);
        int sunX=evening?267:92;
        for(int i=0;i<8;++i)g.DrawLine(&water,sunX-18+i%3*6,154+i*7,sunX+20-i%4*5,154+i*7);
        auto land=evening?Color(49,40,75):Color(18,71,92);
        polygon(land,{{0,147},{42,166},{70,172},{125,209},{190,220},{275,193},{360,161},{360,228},{0,228}});
        for(auto x:{19,39,55,301,321,342}) {
            int y=199-(x%17),height=35+(x%29);
            polygon(land,{{x-14,y},{x,y-height},{x+14,y}});
            polygon(land,{{x-12,y-13},{x,y-height-9},{x+12,y-13}});
        }
        if(evening) {
            polygon(land,{{155,177},{198,177},{192,184},{162,184}});
            polygon(Color(255,237,203),{{176,146},{176,174},{155,174}});
            polygon(Color(255,200,140),{{179,151},{179,174},{194,174}});
        }
    }
    CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    return image.Save(file.c_str(),&png,nullptr)==Ok;
}
int imageWindows(HWND h,bool night) {
    if(auto failure=std::async(std::launch::async,imageCodecs).get())return failure;
    std::string folder=night?"pictures-dark":"pictures-light";
    auto path=std::filesystem::path(folder)/"assets"/"lake.png";
    auto settle=[&] {
        for(int i=0;i<500 && desktop.task.valid();++i){Sleep(10);desktop.poll(h);}
        return !desktop.task.valid();
    };
    auto visible=[&](int id){return IsWindowVisible(GetDlgItem(h,id))!=FALSE;};
    auto& review=imageReview;
    auto& pair=review.pair;
    auto reload=[&]{SendMessageW(h,WM_COMMAND,RELOAD,0);return settle();};
    auto commit=[&](const char* title){
        desktop.start(h,{{"op","commit"},{"version",desktop.version},{"message",title}});
        return settle() && rows.empty() && !review.pair.ready();
    };
    if(!writeLandscape(path,false))return 201;
    desktop.open(h,folder);
    if(!settle() || !visible(PIC_VIEW) || visible(PIC_TWO) || visible(PATCH_VIEW) ||
       pair.before.present() || pair.after.width!=360 || pair.after.height!=228 ||
       pair.after.pixels[3] || !snapshot(h,L"picture-added"))return 202;
    send(h,LOCAL_STAGE,BM_CLICK);
    if(!settle() || desktop.staged!=1 || !pair.after.present() || !commit("添加湖畔插图"))return 203;
    if(!writeLandscape(path,true) || !reload() || !pair.paired() || !visible(PIC_TWO) ||
       visible(LOCAL_HUNK) || visible(DIFF_OPTIONS) || visible(PIC_RANGE) || patchView.total ||
       !snapshot(h,L"picture-two"))return 204;
    if(!fileMenuChecks(h,ITEMS,path,false))return 241;
    auto saved=desktop.version;
    send(h,PIC_SWIPE,BM_CLICK);
    if(!visible(PIC_RANGE) || !snapshot(h,L"picture-swipe"))return 205;
    auto box=review.bounds;
    if(box.right-box.left!=360 || box.bottom-box.top!=228)return 206;
    auto point=[&](int dx){return MAKELPARAM(box.left+dx,box.top+45);};
    send(h,PIC_VIEW,WM_LBUTTONDOWN,MK_LBUTTON,point(50));
    send(h,PIC_VIEW,WM_MOUSEMOVE,MK_LBUTTON,point(255));
    send(h,PIC_VIEW,WM_LBUTTONUP,0,point(270));
    if(GetCapture()==GetDlgItem(h,PIC_VIEW) || review.position!=750 || send(h,PIC_RANGE,TBM_GETPOS)!=750)return 207;
    auto press=[&](WPARAM key,int expected) {
        send(h,PIC_RANGE,WM_KEYDOWN,key);
        send(h,PIC_RANGE,WM_KEYUP,key);
        return review.position==expected && send(h,PIC_RANGE,TBM_GETPOS)==expected;
    };
    if(!press(VK_LEFT,740) || !press(VK_RIGHT,750) || !press(VK_HOME,0) || !press(VK_END,1000))return 231;
    send(h,PIC_VIEW,WM_LBUTTONDOWN,MK_LBUTTON,point(100));
    send(h,PIC_VIEW,WM_MOUSEMOVE,MK_LBUTTON,point(-40));
    if(review.position!=0 || GetCapture()!=GetDlgItem(h,PIC_VIEW))return 232;
    send(h,PIC_BLEND,BM_CLICK);
    if(GetCapture()==GetDlgItem(h,PIC_VIEW))return 233;
    send(h,PIC_RANGE,TBM_SETPOS,TRUE,400);
    SendMessageW(h,WM_HSCROLL,TB_THUMBTRACK,(LPARAM)GetDlgItem(h,PIC_RANGE));
    if(review.position!=400 || !snapshot(h,L"picture-blend"))return 208;
    send(h,PIC_DIFF,BM_CLICK);
    if(visible(PIC_RANGE) || !snapshot(h,L"picture-difference") || desktop.version!=saved)return 209;
    send(h,PIC_TWO,BM_CLICK);
    auto notes=path.parent_path()/L"批注 & notes.txt";
    std::ofstream(notes)<<"Review the illustration.\n";
    if(!reload() || rows.size()!=2)return 234;
    int photo=rows.at(0).value("path","")=="assets/lake.png"?0:1;
    auto selectFile=[&](int index) {
        send(h,ITEMS,LB_SETCURSEL,index);
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),0);
    };
    // Queue a text selection before polling the image worker, then reverse it.
    selectFile(photo);selectFile(1-photo);
    if(!desktop.previewQueued || !settle() || pair.ready() || visible(PIC_VIEW) || !visible(PATCH_VIEW) ||
       patchView.preview.find("Review the illustration.")==std::string::npos)return 235;
    auto target=fileTarget(ITEMS,1-photo);
    if(!target.available() || target.relative.filename()!=notes.filename())return 242;
    RECT rect{};
    if(send(h,ITEMS,LB_GETITEMRECT,photo,(LPARAM)&rect)==LB_ERR)return 246;
    POINT where{rect.left+35,rect.top+5},anchor{};
    ClientToScreen(GetDlgItem(h,ITEMS),&where);
    selectFile(1-photo);
    if(contextRow(h,ITEMS,MAKELPARAM(where.x,where.y),anchor)!=photo)return 247;
    if(!settle() || !pair.paired() || !visible(PIC_VIEW) || visible(PATCH_VIEW) || review.position!=500)return 236;
    if(!std::filesystem::remove(notes) || !reload() || rows.size()!=1 || desktop.version!=saved)return 237;
    send(h,LOCAL_STAGE,BM_CLICK);
    if(!settle() || desktop.staged!=1 || !pair.paired() || !commit("加入落日与帆船"))return 210;
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!settle() || !localLog || !pair.paired() || !snapshot(h,L"picture-history"))return 211;
    if(!fileMenuChecks(h,LOG_FILES,path,false) || fileList(ITEMS))return 243;
    SetWindowPos(h,nullptr,0,0,840,560,SWP_NOZORDER);
    if(!snapshot(h,L"picture-compact") || pair.before.scaledWidth<=0 || pair.before.scaledWidth>=360)return 212;
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    send(h,LOCAL_CHANGES,BM_CLICK);
    if(!settle() || !std::filesystem::remove(path) || !reload() || !pair.before.present() ||
       pair.after.present() || visible(PIC_BLEND) || !snapshot(h,L"picture-deleted"))return 213;
    if(!fileMenuChecks(h,ITEMS,path,true))return 244;
    desktop.start(h,{{"op","stash"},{"version",desktop.version}});
    if(!settle() || !rows.empty() || localView.stashes.empty())return 214;
    send(h,STASH_VIEW,BM_CLICK);
    if(!settle() || !localView.stash || !pair.before.present() || pair.after.present() ||
       !snapshot(h,L"picture-stash"))return 215;
    if(!fileMenuChecks(h,LOG_FILES,path,true))return 245;
    send(h,STASH_VIEW,BM_CLICK);
    if(!settle() || pair.ready() || visible(PIC_VIEW))return 216;
    std::ofstream(path,std::ios::binary)<<"\x89PNG\r\n\x1a\nbad";
    if(!reload() || pair.ready() || !visible(PATCH_VIEW) || patchView.lines.empty() ||
       patchView.lines.front().value.find(L"无法解码")==std::wstring::npos)return 217;
    if(!writeLandscape(path,true) || !reload() || !rows.empty())return 218;
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!settle() || rows.size()!=2 || !pair.paired())return 238;
    selectFile(1);selectFile(0);
    desktop.command(h,RELOAD,0);
    if(!desktop.previewQueued || desktop.deferred!=RELOAD)return 239;
    selectAccount(h,1);
    if(!settle() || localMode || pair.ready() || visible(PIC_VIEW) || desktop.previewQueued || desktop.deferred)return 240;
    workspaces.erase("101"); // Return to the offline dashboard, not the synthetic remote repository.
    selectAccount(h,0);
    return 0;
}
