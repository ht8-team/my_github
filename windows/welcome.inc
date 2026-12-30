// An original vector scene in the right pane. Everything is drawn at the
// destination scale, including the orbit, trail, porthole and star field.
void welcomeSky(HDC dc,RECT area) {
    using namespace Gdiplus;
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    int width=area.right-area.left,height=area.bottom;
    if(width<2 || height<2)return;
    g.SetClip(Rect(area.left,0,width,height));
    LinearGradientBrush sky(Point(0,0),Point(0,height),Color(0xff162238),Color(0xff264c59));
    g.FillRectangle(&sky,int(area.left),0,width,height);
    float scale=std::min(width/400.f,height/550.f);
    g.TranslateTransform(area.left+width*.5f,height*.5f);
    g.ScaleTransform(scale,scale);
    auto disk=[&](int x,int y,int radius,ARGB color) {
        SolidBrush brush{Color(color)};
        g.FillEllipse(&brush,x-radius,y-radius,2*radius,2*radius);
    };
    auto polygon=[&](std::initializer_list<Point> vertices,ARGB color) {
        SolidBrush brush{Color(color)};
        g.FillPolygon(&brush,vertices.begin(),int(vertices.size()));
    };
    auto fillPath=[&](GraphicsPath& path,ARGB color) {
        SolidBrush brush{Color(color)};g.FillPath(&brush,&path);
    };
    auto star=[&](int x,int y,int s,ARGB color) {
        polygon({{x-s,y},{x-1,y-1},{x,y-s},{x+1,y-1},{x+s,y},{x+1,y+1},{x,y+s},{x-1,y+1}},color);
    };
    unsigned seed=1949;
    auto random=[&](int n){seed=1664525u*seed+1013904223u;return int((seed>>8)%n);};
    for(int i=0;i<340;++i) {
        int x=random(900)-450,y=random(1160)-580;
        if(i%15==0)star(x,y,3+random(5),0xbfc3e9ed);
        else disk(x,y,1,i%4==0?0xc0c3e9ed:0x50a1c1de);
    }
    for(int i=0;i<3;++i) {
        Pen orbit(Color(0x304bd5c1),1.1f);
        g.DrawEllipse(&orbit,-308-i*70,-205-i*70,574+140*i,574+140*i);
    }
    auto state=g.Save();
    g.TranslateTransform(-103.f,-174.f);g.RotateTransform(-21.f);
    disk(0,0,30,0xff8371d0);
    disk(-5,-5,24,0xffa695ef);
    Pen ring(Color(0xffd1c1ff),4.f);
    g.DrawArc(&ring,-51,-10,102,20,-52,287);
    g.Restore(state);
    disk(132,131,20,0xff3ca9a1);disk(128,127,15,0xff69dfbb);
    disk(158,103,5,0xfffde49c);
    // Three streams converge on the engine, like merging branches.
    auto trail=[&](int start,int end,ARGB color,float thickness) {
        Pen pen(Color(color),thickness);
        pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);
        g.DrawBezier(&pen,start,490,start,78,-115,219,end,35);
    };
    trail(-170,-43,0xff55cfbf,5.f);trail(-95,-39,0xfff4c669,5.f);trail(-21,-35,0xffa895ef,5.f);
    disk(-34,33,38,0x1cfff1c5);disk(-34,33,26,0x3cfff1c5);
    state=g.Save();g.TranslateTransform(13.f,-36.f);g.RotateTransform(35.f);
    polygon({{-18,68},{0,128},{18,68}},0xffffa457);
    polygon({{-10,68},{0,103},{10,68}},0xffffedb0);
    polygon({{-30,3},{-57,40},{-57,71},{-23,51}},0xff55c6bf);
    polygon({{30,3},{57,40},{57,71},{23,51}},0xff309fa6);
    polygon({{-25,50},{-20,72},{20,72},{25,50}},0xff90b7c8);
    GraphicsPath shell;
    shell.AddBezier(0,-99,-33,-69,-43,0,-26,55);
    shell.AddLine(-26,55,26,55);shell.AddBezier(26,55,43,0,33,-69,0,-99);
    fillPath(shell,0xfff1f8fb);
    GraphicsPath shade;
    shade.AddBezier(0,-99,33,-69,43,0,26,55);shade.AddLine(26,55,3,55);
    shade.AddBezier(3,55,22,5,17,-66,0,-99);
    fillPath(shade,0xffbfdce5);
    GraphicsPath nose;
    nose.AddBezier(-24,-58,-18,-76,-8,-92,0,-99);
    nose.AddBezier(0,-99,8,-92,18,-76,24,-58);
    nose.AddBezier(24,-58,9,-52,-9,-52,-24,-58);fillPath(nose,0xff52d2be);
    disk(0,-15,22,0xffa9cad5);disk(0,-15,18,0xff20324b);
    Pen shine(Color(0xff8ce7ed),3.f);g.DrawArc(&shine,-12,-27,24,24,200,82);
    polygon({{-5,41},{0,22},{5,41},{3,76},{-3,76}},0xff3599a7);
    g.Restore(state);
    star(-130,8,11,0xfff5dc96);star(107,-181,9,0xffa6f2e9);star(71,81,7,0xffb9dce7);
    // Rounded banks of clouds extend past both edges at wide aspect ratios.
    for(int layer=0;layer<3;++layer) {
        ARGB color=layer==0?0xff386172:layer==1?0xff315265:0xff203951;
        int y=int(height/(2*scale))-30+layer*40;
        for(int x=-int(width/scale);x<int(width/scale)+70;x+=52)
            disk(x,y+random(28),60+random(46),color);
    }
}
void welcomeFrame(HWND h,HDC dc,RECT r) {
    auto u=[&](int n){return px(h,n);};
    auto a=welcomeLayout(h,r);
    welcomeSky(dc,{a.split,0,r.right,r.bottom});
    int x=a.left,y=a.top,end=x+a.width;
    label(dc,{x,y,end,y+u(46)},L"欢迎使用 MyGitHub",uiFonts(h).brandFont,ink);
    label(dc,{x,u(5),end,u(28)},wide("v" MYGH_VERSION),uiFonts(h).smallFont,muted);
    label(dc,{x,y+u(58),end,y+u(81)},L"登录 GitHub.com，管理仓库、议题和拉取请求。",uiFonts(h).bodyFont,ink);
    label(dc,{x,y+u(82),end,y+u(105)},L"在官网使用账号密码或通行密钥，授权后自动记住账号。",uiFonts(h).bodyFont,muted);
    label(dc,{x,y+u(196),end,y+u(220)},L"也可以直接使用本地 Git",uiFonts(h).compactBold,ink);
    fill(dc,{x,r.bottom-u(76),end,r.bottom-u(76)+1},border());
    label(dc,{x,r.bottom-u(67),end,r.bottom-u(45)},L"账号凭据由 Windows 加密保存。每个账号可单独设置代理。",uiFonts(h).smallFont,muted);
}
