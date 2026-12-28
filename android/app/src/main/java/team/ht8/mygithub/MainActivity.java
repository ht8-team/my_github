package team.ht8.mygithub;

import android.app.*;
import android.os.Bundle;
import android.content.Intent;
import java.io.*;
import android.graphics.*;
import android.graphics.drawable.GradientDrawable;
import android.text.*;
import android.view.*;
import android.widget.*;
import org.json.*;
import java.util.*;
import java.util.concurrent.*;
import java.util.function.Consumer;
import static java.nio.charset.StandardCharsets.UTF_8;

public final class MainActivity extends Activity {
    static { System.loadLibrary("mygithub"); }
    static native byte[] dav(byte[] server,byte[] pass,byte[] profiles,byte[] ca);
    static native byte[] restore(byte[] zip,byte[] password);
    static native byte[] backup(byte[] profiles,byte[] password);
    static native byte[] call(byte[] profile, byte[] request, byte[] roots);
    static native byte[] download(byte[] profile,byte[] asset,byte[] ca,int fd);
    private Places places;
    private HorizontalScrollView ribbon;
    private LinearLayout actions;
    private JSONObject pendingAsset,assetOwner;
    private int ACTION=0xff0969da;
    private JSONArray styles;
    private int style;
    private int SURFACE=Color.WHITE,TINT=0xffdceafd,INK=0xff17273b, MUTED=0xff526981, BLUE=0xff1055b7, BG=0xfff3f6fb;
    private final ExecutorService worker = Executors.newFixedThreadPool(3);
    private Workspace workspace;
    private JSONObject displayedList;
    private boolean destroyed;
    private LinearLayout nav,top,bar,homePlaces;
    private ScrollView homeScroll;
    private TextView appTitle;
    private ImageButton findRepo,createIssue,options;
    private int divider=0xffe6e9ed;
    private int tab;
    private ArrayDeque<JSONObject> history = new ArrayDeque<>();
    private final ArrayList<JSONObject> profiles = new ArrayList<>();
    private Vault vault;
    private ProxyLibrary proxies;
    private JSONObject active;
    private String browserSession="";
    private JSONObject loginConfig;
    private JSONObject localLogin(JSONObject q) {
        try {
            return new JSONObject(new String(call("{}".getBytes(UTF_8),q.toString().getBytes(UTF_8),new byte[0]),UTF_8));
        } catch(Exception e) { return json("error","无法初始化登录"); }
    }
    private void cancelBrowser() {
        if(browserSession.isEmpty())return;
        localLogin(json("op","browserCancel","session",browserSession));
        browserSession="";
    }
    private int version,previewRevision;
    private TextView account, status;
    private SourceView detail;
    private LinearLayout tools;
    private LinearLayout list;
    private ScrollView scroll, preview;
    private FilePane filePane;
    private JSONObject document;
    private boolean wide;
    private int dp(int v) { return Math.round(v*getResources().getDisplayMetrics().density); }
    private LinearLayout box(boolean row) {
        LinearLayout view = new LinearLayout(this);
        view.setOrientation(row ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
        if (row) view.setGravity(Gravity.CENTER_VERTICAL);
        return view;
    }
    private void paint(View v, int fill) {
        GradientDrawable shape = new GradientDrawable();
        shape.setCornerRadius(dp(12)); shape.setColor(fill); v.setBackground(shape);
    }
    private TextView label(CharSequence s, int size, int color, boolean strong) {
        TextView t = new TextView(this);
        t.setText(s); t.setTextSize(size); t.setTextColor(color);
        if (strong) t.setTypeface(Typeface.DEFAULT_BOLD);
        t.setPadding(dp(12),dp(7),dp(12),dp(7));
        return t;
    }
    private TextView button(String name, Runnable action) {
        TextView b = label(name,14,BLUE,true);
        b.setGravity(Gravity.CENTER); b.setMinHeight(dp(48)); b.setFocusable(true);
        b.setOnClickListener(v -> action.run());
        b.setBackgroundResource(android.R.drawable.list_selector_background);
        return b;
    }
    private static JSONObject json(Object... pairs) {
        JSONObject o = new JSONObject();
        try { for(int i=0;i<pairs.length;i+=2) o.put((String)pairs[i], pairs[i+1]); }
        catch(JSONException e) { throw new IllegalArgumentException(); }
        return o;
    }
    private static LinearLayout.LayoutParams stretch() { return new LinearLayout.LayoutParams(0,-2,1); }
    private static JSONObject req(String op) { return json("op",op); }

    @Override public void onCreate(Bundle saved) {
        boolean night=(getResources().getConfiguration().uiMode & android.content.res.Configuration.UI_MODE_NIGHT_MASK)
            ==android.content.res.Configuration.UI_MODE_NIGHT_YES;
        if(night) {
            setTheme(android.R.style.Theme_Material_NoActionBar);divider=0xff30363d;
            INK=0xffedf3fa;MUTED=0xffa3b5cc;BLUE=0xff91bfff;BG=0xff0d1117;SURFACE=0xff161d27;TINT=0xff1a3354;
        }
        styles=localLogin(json("op","appearance","night",night)).optJSONArray("choices");
        style=getPreferences(0).getInt("style",0);
        if(styles!=null && styles.length()>0) {
            if(style<0 || style>=styles.length())style=0;
            JSONObject colors=styles.optJSONObject(style);
            BG=Color.BLACK|colors.optInt("canvas");SURFACE=Color.BLACK|colors.optInt("paper");
            TINT=Color.BLACK|colors.optInt("selection");BLUE=Color.BLACK|colors.optInt("link");
            ACTION=Color.BLACK|colors.optInt("action");
        }
        super.onCreate(saved);
        Object retained=getLastNonConfigurationInstance();
        workspace=retained instanceof Workspace?(Workspace)retained:new Workspace();
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        wide = getResources().getConfiguration().screenWidthDp >= 720;
        loginConfig=localLogin(req("loginConfig"));
        vault = new Vault(this);
        try {places=new Places(this);}catch(Exception e){toast("无法加载本机置顶记录");}
        proxies=new ProxyLibrary(this,(route,done)->run(route,req("proxyCheck"),done));
        LinearLayout root = box(false);
        root.setBackgroundColor(BG);
        root.setOnApplyWindowInsetsListener((v,i)-> {
            v.setPadding(dp(6)+i.getSystemWindowInsetLeft(),i.getSystemWindowInsetTop(),
                         dp(6)+i.getSystemWindowInsetRight(),i.getSystemWindowInsetBottom());
            return i;
        });
        top=box(true);
        LinearLayout branding=box(false);
        appTitle=label("MyGitHub",20,INK,true);
        appTitle.setPadding(dp(12),dp(2),dp(8),0);
        appTitle.setIncludeFontPadding(false);
        branding.addView(appTitle);
        TextView versionLabel=label("v"+BuildConfig.VERSION_NAME,11,MUTED,false);
        versionLabel.setPadding(dp(12),0,dp(8),dp(2));
        versionLabel.setIncludeFontPadding(false);
        branding.addView(versionLabel);
        top.addView(branding);
        account = button("添加账号",this::choose);
        account.setContentDescription("切换或添加账号");
        account.setMaxLines(1); account.setEllipsize(TextUtils.TruncateAt.END);
        top.addView(account,stretch());
        findRepo=iconAction(R.drawable.home_search,"搜索仓库",this::search);
        createIssue=iconAction(R.drawable.home_add,"新建 Issue",this::newIssue);
        options=iconAction(R.drawable.home_more,"更多选项",this::showOptions);
        root.addView(top);
        tools = box(true);
        tools.addView(button("返回",this::back));
        tools.addView(label("MyGitHub",16,INK,true),stretch());
        tools.addView(button("搜索",this::search));
        root.addView(tools);
        bar=box(true);
        status = label("",13,MUTED,false);
        status.setMaxLines(2);
        bar.addView(status,stretch()); bar.addView(button("刷新",()->{remember();refresh();}));
        root.addView(bar);
        ribbon=new HorizontalScrollView(this);actions=box(true);
        ribbon.addView(actions);ribbon.setVisibility(View.GONE);
        root.addView(ribbon);
        LinearLayout body = box(true);
        list = box(false); scroll = new ScrollView(this); scroll.addView(list);
        FrameLayout left=new FrameLayout(this);
        filePane=new FilePane(this);
        left.addView(scroll);left.addView(filePane);
        body.addView(left,new LinearLayout.LayoutParams(wide?dp(320):-1,-1));
        if (wide) {
            detail = new SourceView(this,INK,MUTED);
            preview = new ScrollView(this); preview.addView(detail); paint(preview,SURFACE);
            body.addView(preview,new LinearLayout.LayoutParams(0,-1,1));
            homePlaces=box(false);homeScroll=new ScrollView(this);homeScroll.addView(homePlaces);
            homeScroll.setVisibility(View.GONE);homeScroll.setBackgroundColor(SURFACE);
            body.addView(homeScroll,new LinearLayout.LayoutParams(0,-1,1));
        }
        root.addView(body,new LinearLayout.LayoutParams(-1,0,1));
        nav=box(true);nav.setPadding(0,dp(4),0,dp(4));nav.setBackgroundColor(SURFACE);

        for(String name:new String[]{"首页","消息","探索","我的"}) {
            int index=nav.getChildCount();
            TextView item=button(name,()->{
                if(tab==index && history.size()>1) {while(history.size()>1)history.pop();refresh();}
                else switchTab(index);
            });
            item.setTextSize(12);item.setPadding(0,dp(3),0,dp(3));

            item.setCompoundDrawablePadding(dp(3));
            if(index==3) {
                item.setTag("profile-tab");item.setContentDescription("我的，长按切换账号");
                item.setOnLongClickListener(v->{choose();return true;});
            }
            nav.addView(item,stretch());
        }
        View rule=new View(this);rule.setBackgroundColor(divider);root.addView(rule,-1,dp(1));
        root.addView(nav);
        setContentView(root);toolbar("");
        try { profiles.addAll(vault.load()); }
        catch (Exception e) { status.setText("无法解锁本地账号，请检查系统密钥库"); return; }
        String last = getPreferences(0).getString("last","");
        if(saved!=null)last=saved.getString("id",last);
        JSONObject selected = last.isEmpty() && !profiles.isEmpty()? profiles.get(0) : null;
        for (JSONObject p:profiles) if (p.optString("id").equals(last)) selected = p;
        select(selected);
        if(vault.failedCount()>0)new AlertDialog.Builder(this).setTitle("部分档案不可用")
            .setMessage(vault.failedCount()+" 个档案无法解锁，其他账号仍可使用。可重新登录或恢复备份，原加密记录将保留。")
            .setPositiveButton("知道了",null).setNeutralButton("恢复备份",(d,i)->importZip()).show();
        if(saved==null)handleShare(getIntent());
    }
    @Override protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        // The browser return link only foregrounds this activity. The native
        // loopback receiver is the sole source of authorization results.
        handleShare(intent);
    }
    private void handleShare(Intent intent) {
        if(active!=null && browserSession.isEmpty() && Intent.ACTION_SEND.equals(intent.getAction())) {
            String link=intent.getStringExtra(Intent.EXTRA_TEXT);
            if(link!=null && link.length()<=8192 && link.startsWith("https://github.com/login/oauth/authorize?"))
                authorize(link.trim());
            else Toast.makeText(this,"仅支持 GitHub OAuth 授权链接",Toast.LENGTH_LONG).show();
        }
    }

    @Override protected void onSaveInstanceState(Bundle out) {
        if (active != null) out.putString("id",active.optString("id"));
        super.onSaveInstanceState(out);
    }
    @Override public Object onRetainNonConfigurationInstance() {
        remember();return workspace;
    }
    @Override protected void onDestroy() { destroyed=true; ++version; cancelBrowser();worker.shutdownNow(); super.onDestroy(); }
    @Override public void onBackPressed() { if (history.size()>1) back(); else super.onBackPressed(); }
    private void back() { if (history.size()>1) { history.pop(); refresh(); } }
    private void select(JSONObject p) {
        remember(); ++version;
        filePane.clear();scroll.setVisibility(View.VISIBLE);document=null;displayedList=null;active=p; history=new ArrayDeque<>(); list.removeAllViews();
        getPreferences(0).edit().putString("last",p==null?(profiles.isEmpty()?"":"choose"):p.optString("id")).apply();
        account.setText(p==null?(profiles.isEmpty()?"＋ 添加账号":"选择账号  ▾"):display(p)+"  ▾");
        account.setContentDescription(p==null?(profiles.isEmpty()?"添加账号":"选择已保存的账号"):display(p)+"，切换账号");
        boolean git=p!=null && p.has("sshRepo");
        nav.setVisibility(p==null?View.GONE:View.VISIBLE);
        nav.getChildAt(1).setVisibility(git?View.GONE:View.VISIBLE);
        nav.getChildAt(2).setVisibility(git?View.GONE:View.VISIBLE);
        tools.setVisibility(View.GONE);
        tools.getChildAt(2).setVisibility(git?View.GONE:View.VISIBLE);
        clearRibbon();
        if (wide) {detail.display("",false);detail.setTag(null);}
        if (p!=null) { switchTab(workspace.forProfile(p).activeTab); return; }
        toolbar("");
        status.setText("从这里连接 GitHub");
        list.addView(label("你的代码与协作",25,INK,true));
        list.addView(label("在 GitHub 官网用账号密码或通行密钥登录。授权后会在本机加密保存，下次可直接使用。",16,MUTED,false));
        TextView signIn=button("用 GitHub 账号登录",()->edit(null,true));
        paint(signIn,ACTION);signIn.setTextColor(Color.WHITE);list.addView(signIn);
        list.addView(button("添加 GitHub 账号 · Token、SSH 或代理",()->edit(null)));
        list.addView(button("恢复加密 ZIP",this::importZip));
        list.addView(button("WebDAV 同步",this::webdav));
        list.addView(button("代理管理",()->proxies.show(null)));
        list.addView(button("界面风格",this::appearance));
    }
    private static final int PICK_SSH=71, SAVE_ZIP=72, OPEN_ZIP=73, SAVE_ASSET=74;
    private void toast(String text){Toast.makeText(this,text,Toast.LENGTH_LONG).show();}
    private void pickAsset(JSONObject asset) {
        String name=asset.optString("name").replaceAll("[^\\p{L}\\p{N}._ -]","_").replaceFirst("^[. ]+","");
        if(name.isEmpty())name="release.bin";
        assetOwner=active;pendingAsset=asset;
        try {
            startActivityForResult(new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                .setType("application/octet-stream").putExtra(Intent.EXTRA_TITLE,name),SAVE_ASSET);
        } catch(android.content.ActivityNotFoundException e){
            assetOwner=pendingAsset=null;toast("系统文件选择器不可用");
        }
    }
    private void saveAsset(JSONObject owner,JSONObject asset,android.net.Uri uri) {
        toast("正在下载并校验 "+asset.optString("name"));
        worker.execute(()->{
            String result;
            try {
                File temp=File.createTempFile("asset-",".part",getCacheDir());
                try(android.os.ParcelFileDescriptor fd=android.os.ParcelFileDescriptor.open(temp,
                        android.os.ParcelFileDescriptor.MODE_READ_WRITE)) {
                    // The kernel reclaims the private staging file even after process death.
                    if(!temp.delete())throw new IOException();
                    JSONObject reply=new JSONObject(new String(download(owner.toString().getBytes(UTF_8),
                        asset.toString().getBytes(UTF_8),Vault.roots(this).getBytes(UTF_8),fd.getFd()),UTF_8));
                    if(!reply.optBoolean("ok"))result=reply.optString("error");
                    else {
                        android.system.Os.lseek(fd.getFileDescriptor(),0,android.system.OsConstants.SEEK_SET);
                        try(InputStream input=new android.os.ParcelFileDescriptor.AutoCloseInputStream(
                                android.os.ParcelFileDescriptor.dup(fd.getFileDescriptor()));
                            OutputStream output=getContentResolver().openOutputStream(uri,"wt")) {
                            byte[] buffer=new byte[65536];
                            int n;
                            while((n=input.read(buffer))!=-1)output.write(buffer,0,n);
                        }
                        result=reply.optBoolean("verified")?"已保存 · SHA-256 校验通过":"已保存 · 仅校验了文件大小";
                    }
                } finally {temp.delete();}
            } catch(Exception e){result="保存失败，请检查可用空间和写入权限";}
            String message=result;
            runOnUiThread(()->{if(!destroyed && owner==active)toast(message);});
        });
    }
    private void davPreview(JSONArray entries) {
        String[] names=new String[entries.length()];
        for(int i=0;i<names.length;i++) {
            JSONObject p=entries.optJSONObject(i);
            names[i]=display(p)+" · "+p.optString("mode","direct");
        }
        new AlertDialog.Builder(this).setTitle("选择要核验的账号").setItems(names,(dialog,index)->{
            JSONObject p=entries.optJSONObject(index);
            for(JSONObject old:profiles)if(old.optString("id").equals(p.optString("id"))) {
                new AlertDialog.Builder(this).setTitle("更新 "+display(old)+"？")
                    .setMessage("核验并保存后将替换本机同一账号的登录信息和代理。")
                    .setNegativeButton("取消",null).setPositiveButton("核对账号",(d,i)->edit(old,false,p)).show();
                return;
            }
            reviewImport(p);
        }).setNegativeButton("取消",null).show();
    }
    // A new profile is only written after GitHub confirms the identity in the backup.
    void reviewImport(JSONObject p) {
        String route=AccountPicker.route(p);
        if(!"direct".equals(p.optString("mode","direct")))route+=" · "+p.optString("host")+":"+p.optInt("port");
        TextView note=label("连接方式 · "+route+"\n请核对账号和网络。授权仍有效时，无需再次输入设备码。",15,INK,false);
        note.setPadding(dp(22),dp(16),dp(22),dp(8));
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle("恢复 "+display(p)).setView(note)
            .setPositiveButton("验证并登录",null).setNegativeButton("取消",null)
            .setNeutralButton("编辑",(d,i)->edit(null,false,p)).create();
        dialog.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        dialog.show();
        Button login=dialog.getButton(-1);
        login.setFilterTouchesWhenObscured(true);
        login.setOnClickListener(v->{
            login.setEnabled(false);dialog.getButton(-3).setEnabled(false);
            note.setText("正在验证 "+display(p)+"…");
            run(p,req("check"),r->{
                if(!dialog.isShowing())return;
                login.setEnabled(true);dialog.getButton(-3).setEnabled(true);
                if(!r.optBoolean("ok")){note.setText(r.optString("error")+"。可编辑代理或重新登录。");return;}
                if(!sameIdentity(p,r)){note.setText("验证结果与备份账号不同，未保存。");return;}
                for(JSONObject existing:profiles)if(sameIdentity(existing,r)){note.setText("此账号已存在，未覆盖。");return;}
                try {
                    p.put("login",r.getString("login"));
                    vault.save(p);profiles.add(p);dialog.dismiss();select(p);
                } catch(Exception e){note.setText("无法安全保存账号");}
            });
        });
    }
    static boolean sameIdentity(JSONObject p,JSONObject reply) {
        return !p.optString("id").isEmpty() && p.optString("id").equals(reply.optString("id"));
    }
    // The remembered value stays outside both the profile list and the UI.
    final class BackupKey {
        private final Vault keys=new Vault(MainActivity.this,"backup-key");
        private final EditText field;
        private String saved="";
        private boolean retry;
        BackupKey(LinearLayout panel) {
            try {
                for(JSONObject record:keys.load())
                    if("0".equals(record.optString("id")))saved=record.optString("password");
            } catch(Exception ignored) {}
            field=input(panel,"","",true);
            field.setFilters(new InputFilter[0]);hint();
        }
        private void hint() {
            field.setHint(retry?"请重新输入备份密码":saved.isEmpty()?"备份密码 · 成功后在本机加密记住":"已记住备份密码，留空复用或输入新密码");
        }
        String value() {
            String typed=field.getText().toString();
            return typed.isEmpty() && !retry?saved:typed;
        }
        void failed(){retry=true;hint();field.requestFocus();}
        void remember(String password) {
            if(password.equals(saved))return;
            try {
                keys.save(json("id","0","password",password));
                saved=password;retry=false;
            } catch(Exception e){toast("本次操作成功，但未能记住密码，请另行妥善保管。");}
        }
        boolean forget() {
            if(!keys.remove("0")){toast("无法删除已记住的密码");return false;}
            saved="";retry=false;hint();return true;
        }
    }
    private void webdav() {
        LinearLayout panel=box(false);panel.setPadding(dp(20),0,dp(20),0);
        panel.addView(label("直连 HTTPS 文件地址。上传时保留远端独有账号，同一账号以本机为准。",14,INK,false));
        EditText url=input(panel,"https://dav.example.com/backup.zip","",false);
        EditText user=input(panel,"WebDAV 用户名","",false);
        EditText secret=input(panel,"WebDAV 应用密码","",true);
        BackupKey key=new BackupKey(panel);
        EditText pass=key.field;
        secret.setFilters(new InputFilter[0]);
        TextView info=label("备份密码在本机加密保存，WebDAV 应用密码仅用于本次连接。",13,MUTED,false);panel.addView(info);
        ScrollView scroll=new ScrollView(this);scroll.addView(panel);
        AlertDialog d=new AlertDialog.Builder(this).setTitle("WebDAV 同步").setView(scroll)
            .setPositiveButton("下载预览",null).setNegativeButton("取消",null)
            .setNeutralButton(profiles.isEmpty()?null:"上传合并",null).create();
        d.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        d.show();
        for(int which:new int[]{-1,-3}) {
            boolean upload=which==-3;
            if(upload && profiles.isEmpty())continue;
            Runnable start=()->{
                if(!d.isShowing() || isDestroyed())return;
                String value=key.value();
                if(value.trim().isEmpty()){info.setText("请输入备份密码");return;}
                byte[] server=json("url",url.getText().toString().trim(),"user",user.getText().toString(),
                    "password",secret.getText().toString()).toString().getBytes(UTF_8);
                byte[] pw=value.getBytes(UTF_8);
                byte[] records=upload?new JSONArray(profiles).toString().getBytes(UTF_8):null;
                pass.setText("");secret.setText("");info.setText("正在同步加密备份…");
                View[] fields={url,user,secret,pass,d.getButton(-1),d.getButton(-2),d.getButton(-3)};
                d.setCancelable(false);
                for(View v:fields)if(v!=null)v.setEnabled(false);
                worker.execute(()->{
                    byte[] raw=null;
                    JSONObject parsed;
                    try {
                        raw=dav(server,pw,records,Vault.roots(this).getBytes(UTF_8));
                        parsed=new JSONObject(new String(raw,UTF_8));
                    } catch(Exception e){parsed=json("error","无法同步，请检查网络和证书");}
                    finally {
                        for(byte[] data:new byte[][]{server,pw,records,raw})if(data!=null)Arrays.fill(data,(byte)0);
                    }
                    JSONObject response=parsed;
                    runOnUiThread(()->{
                        if(isDestroyed() || !d.isShowing())return;
                        d.setCancelable(true);
                        for(View v:fields)if(v!=null)v.setEnabled(true);
                        if(response.has("error")){
                            String error=response.optString("error");info.setText(error);
                            if(error.contains("备份密码"))key.failed();
                            return;
                        }
                        key.remember(value);d.dismiss();
                        if(upload)toast("已更新远端加密备份");
                        else davPreview(response.optJSONArray("result"));
                    });
                });
            };
            d.getButton(which).setFilterTouchesWhenObscured(true);
            d.getButton(which).setOnClickListener(v->{
                if(!upload){start.run();return;}
                new AlertDialog.Builder(this).setTitle("上传全部 "+profiles.size()+" 个档案？")
                    .setMessage("将加密上传令牌、SSH 私钥、口令及代理配置。远端同一账号会更新。")
                    .setNegativeButton("取消",null).setPositiveButton("上传合并",(x,i)->start.run()).show();
            });
        }
    }
    private void importZip() {
        try {
            startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*")
                .addCategory(Intent.CATEGORY_OPENABLE),OPEN_ZIP);
        } catch(android.content.ActivityNotFoundException e){status.setText("系统文件选择器不可用");}
    }
    private void unlock(android.net.Uri uri) {
        LinearLayout panel=box(false);panel.setPadding(dp(16),0,dp(16),0);
        panel.addView(label("仅导入自己导出的 MyGitHub 加密备份。解密后可选择档案并核对代理，已有账号会跳过。",14,INK,false));
        BackupKey key=new BackupKey(panel);
        EditText password=key.field;
        TextView note=label("",13,MUTED,false);panel.addView(note);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle("恢复加密 ZIP").setView(panel)
            .setPositiveButton("解密",null).setNegativeButton("取消",null).create();
        dialog.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        dialog.show();
        dialog.getButton(-1).setOnClickListener(v->{
            String value=key.value();
            if(value.isEmpty()){note.setText("请输入备份密码");return;}
            byte[] pw=value.getBytes(UTF_8);password.setText("");
            dialog.getButton(-1).setEnabled(false);note.setText("正在读取备份…");
            worker.execute(()->{
                ArrayList<JSONObject> entries=new ArrayList<>();
                byte[] decoded=null;
                try(InputStream input=getContentResolver().openInputStream(uri);
                    ByteArrayOutputStream zip=new ByteArrayOutputStream()) {
                    byte[] buf=new byte[16384];int n;
                    while((n=input.read(buf))!=-1) {
                        if(zip.size()+n>64*1024*1024)throw new IOException();
                        zip.write(buf,0,n);
                    }
                    decoded=restore(zip.toByteArray(),pw);
                    if(decoded==null)throw new IOException();
                    JSONArray items=new JSONArray(new String(decoded,UTF_8));
                    for(int i=0;i<items.length();i++)entries.add(items.getJSONObject(i));
                } catch(Exception e) {entries.clear();}
                finally {Arrays.fill(pw,(byte)0);if(decoded!=null)Arrays.fill(decoded,(byte)0);}
                runOnUiThread(()->{
                    if(isDestroyed() || !dialog.isShowing())return;
                    dialog.getButton(-1).setEnabled(true);
                    if(entries.isEmpty()){key.failed();note.setText("密码错误、文件过大或备份无效。请核对后重新输入，原密码未改动。");return;}
                    key.remember(value);
                    entries.removeIf(p->profiles.stream().anyMatch(a->a.optString("id").equals(p.optString("id"))));
                    if(entries.isEmpty()){note.setText("备份中的账号已全部存在");return;}
                    dialog.dismiss();
                    if(entries.size()==1)reviewImport(entries.get(0));
                    else davPreview(new JSONArray(entries));
                });
            });
        });
        if(!key.saved.isEmpty())dialog.getButton(-1).performClick();
    }
    private Consumer<String> picked;
    private Runnable archiveWritten;
    private byte[] archive;

    private void pick(Consumer<String> callback) {
        picked=callback;
        try {
            startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"),PICK_SSH);
        } catch (android.content.ActivityNotFoundException e) {
            picked=null; status.setText("系统文件选择器不可用");
        }
    }
    @Override protected void onActivityResult(int code,int result,Intent data) {
        super.onActivityResult(code,result,data);
        if(code==SAVE_ASSET) {
            JSONObject asset=pendingAsset,owner=assetOwner;
            pendingAsset=assetOwner=null;
            if(result==RESULT_OK && data!=null && data.getData()!=null) {
                if(asset!=null && owner==active && "content".equals(data.getData().getScheme()))
                    saveAsset(owner,asset,data.getData());
                else toast("请在原账号中重新选择附件");
            }
            return;
        }
        if(code!=PICK_SSH && code!=SAVE_ZIP && code!=OPEN_ZIP) return;
        Consumer<String> receive=picked; picked=null;
        byte[] zip=archive; archive=null;
        Runnable written=archiveWritten;archiveWritten=null;
        if(result!=RESULT_OK || data==null || data.getData()==null) return;
        android.net.Uri uri=data.getData();
        if(!"content".equals(uri.getScheme())) {status.setText("请选择系统文档");return;}
        if(code==OPEN_ZIP){unlock(uri);return;}
        if(code==SAVE_ZIP && zip!=null) {
            worker.execute(()->{
                try {
                    try(OutputStream out=getContentResolver().openOutputStream(uri,"wt")) {out.write(zip);}
                    runOnUiThread(()->{
                        if(written!=null)written.run();
                        status.setText("已保存加密 ZIP，请妥善保管密码");
                    });
                } catch(Exception e) {runOnUiThread(()->status.setText("无法写入备份，请重新导出"));}
            });
        } else if(code==PICK_SSH && receive!=null) {
            worker.execute(()->{
                byte[] buffer=new byte[65537];
                try(InputStream in=getContentResolver().openInputStream(uri)) {
                    int used=0,n;
                    while(used<buffer.length && (n=in.read(buffer,used,buffer.length-used))>0) used+=n;
                    if(used==0 || used==buffer.length) throw new IOException();
                    String value=new String(buffer,0,used,UTF_8);
                    runOnUiThread(()->{if(!isDestroyed())receive.accept(value);});
                } catch(Exception e) {
                    runOnUiThread(()->Toast.makeText(this,"请选择 64 KiB 以内的密钥或证书",Toast.LENGTH_LONG).show());
                } finally { Arrays.fill(buffer,(byte)0); }
            });
        } else status.setText("操作中断，请重新选择文件");
    }

    AlertDialog exportZip(List<JSONObject> records, java.util.function.BiConsumer<byte[],Runnable> save) {
        LinearLayout panel=box(false);panel.setPadding(dp(16),0,dp(16),0);
        panel.addView(label("将导出全部 "+records.size()+" 个档案，包含令牌、代理密码、SSH 私钥、口令和证书。请使用独立长密码，仅保存到可信位置。",14,INK,false));
        BackupKey key=new BackupKey(panel);
        EditText pass=key.field;
        TextView warning=label("导出成功后在本机加密记住密码。旧备份仍需原密码。",13,MUTED,false);panel.addView(warning);
        ScrollView frame=new ScrollView(this);frame.addView(panel);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle("导出加密 ZIP").setView(frame)
            .setPositiveButton("选择保存位置",null).setNegativeButton("取消",null)
            .setNeutralButton(key.saved.isEmpty()?null:"忘记本机密码",null).create();
        dialog.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        dialog.show();
        if(!key.saved.isEmpty())dialog.getButton(-3).setOnClickListener(v->{
            if(key.forget()){v.setVisibility(View.GONE);warning.setText("已忘记密码，旧备份仍需原密码。");}
        });
        dialog.getButton(-1).setFilterTouchesWhenObscured(true);
        dialog.getButton(-1).setOnClickListener(v->{
            String value=key.value();
            if(value.trim().isEmpty()) {warning.setText("请输入备份密码");return;}
            byte[] pw=value.getBytes(UTF_8);
            byte[] input=new JSONArray(records).toString().getBytes(UTF_8);
            pass.setText("");if(!key.saved.isEmpty())dialog.getButton(-3).setEnabled(false);dialog.getButton(-1).setEnabled(false);
            warning.setText("正在加密…");
            worker.execute(()->{
                byte[] encrypted;
                try {
                    byte[] zip=backup(input,pw);
                    byte[] check=zip==null?null:restore(zip,pw);
                    encrypted=check==null?null:zip;
                    if(check!=null)Arrays.fill(check,(byte)0);
                }
                finally { Arrays.fill(input,(byte)0); Arrays.fill(pw,(byte)0); }
                runOnUiThread(()->{
                    if(isDestroyed() || !dialog.isShowing())return;
                    dialog.dismiss();
                    if(encrypted==null){status.setText("无法加密备份");return;}
                    save.accept(encrypted,()->key.remember(value));
                });
            });
        });
        return dialog;
    }

    private void saveZip(byte[] encrypted,Runnable written) {
        archive=encrypted;archiveWritten=written;
        try {
            startActivityForResult(new Intent(Intent.ACTION_CREATE_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE).setType("application/zip")
                .putExtra(Intent.EXTRA_TITLE,"MyGitHub-backup.zip"),SAVE_ZIP);
        } catch(android.content.ActivityNotFoundException e) {
            archive=null;archiveWritten=null;status.setText("系统文件选择器不可用");
        }
    }

    private static String display(JSONObject p) {return AccountPicker.identity(p);}
    private void choose() {
        if(profiles.isEmpty()){edit(null);return;}
        AccountPicker.show(this,profiles,active,this::select,this::edit,()->edit(null),()->proxies.show(null));
    }

    private void run(JSONObject profile, JSONObject query, Consumer<JSONObject> done) {
        // Modal requests have their own lifetime. Only navigation invalidates a page.
        byte[] queryBytes=query.toString().getBytes(UTF_8);
        worker.execute(()->{
            try {
                String ca = profile.has("sshRepo")?"":Vault.roots(this);
                byte[] bytes = call(profile.toString().getBytes(UTF_8),queryBytes,ca.getBytes(UTF_8));
                JSONObject result = new JSONObject(new String(bytes,UTF_8));
                runOnUiThread(()-> { if (!destroyed && !isFinishing()) done.accept(result); });
            } catch(Exception e) {
                runOnUiThread(()-> { if(!destroyed && !isFinishing()) done.accept(json("error","系统证书或响应读取失败")); });
            }
        });
    }
    private EditText input(LinearLayout parent, String name, String s, boolean secret) {
        EditText field = new EditText(this);
        field.setHint(name); field.setSingleLine(); field.setTextSize(15);
        field.setSaveEnabled(false); field.setImportantForAutofill(View.IMPORTANT_FOR_AUTOFILL_NO);
        if(secret) field.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_PASSWORD);
        field.setText(s); parent.addView(field,new LinearLayout.LayoutParams(-1,dp(52)));
        return field;
    }
    private void browser(String url) {
        try {
            startActivity(new android.content.Intent(android.content.Intent.ACTION_VIEW,android.net.Uri.parse(url)));
        } catch(android.content.ActivityNotFoundException e) {
            Toast.makeText(this,"请安装浏览器",Toast.LENGTH_LONG).show();
        }
    }
    private void chooseLoginBrowser(String url) {
        Intent view=new Intent(Intent.ACTION_VIEW,android.net.Uri.parse(url)).addCategory(Intent.CATEGORY_BROWSABLE);
        try {
            startActivity(Intent.createChooser(view,"选择登录 GitHub 的浏览器"));
        } catch(android.content.ActivityNotFoundException e) {
            toast("请安装可打开 GitHub 的浏览器");
        }
    }
    private void authorize() { authorize(""); }
    private void authorize(String sharedLink) {
        if(profiles.isEmpty()){choose();return;}
        ArrayList<JSONObject> web=new ArrayList<>();
        for(JSONObject p:profiles) if(!p.has("sshRepo")) web.add(p);
        if(web.isEmpty()){toast("请先添加 GitHub 网页或令牌账号");return;}
        String[] names=new String[web.size()];
        for(int i=0;i<web.size();i++)names[i]=display(web.get(i));
        new AlertDialog.Builder(this).setTitle("用哪个账号授权其他应用？").setItems(names,(dialog,index)->{
            JSONObject p=web.get(index);
            LinearLayout form=box(false);form.setPadding(dp(16),0,dp(16),0);
            form.addView(label("请在 GitHub 页面核对 "+names[index]+"、应用名和权限。浏览器使用自己的登录状态与网络。",15,INK,false));
            form.addView(label("请粘贴原始 GitHub 授权链接。设备码方式请留空，并在网页手动核对账号。需要原浏览器会话时请在原窗口完成。",14,MUTED,false));
            EditText link=input(form,"https://github.com/login/oauth/authorize?…",sharedLink,false);
            TextView hint=label("",13,MUTED,false);form.addView(hint);
            AlertDialog d=new AlertDialog.Builder(this).setTitle("授权其他应用").setView(form)
                .setPositiveButton("前往 GitHub",null).setNegativeButton("取消",null).show();
            d.getButton(-1).setOnClickListener(v->{
                String raw=link.getText().toString().trim();
                run(json("login",p.optString("login")),json("op","authorize","link",raw),r->{
                    if(!d.isShowing())return;
                    if(!r.optBoolean("ok")){hint.setText(r.optString("error"));return;}
                    d.dismiss();chooseLoginBrowser(r.optString("url"));
                });
            });
        }).show();
    }
    private void webLogin(JSONObject route,boolean full,boolean notices,Consumer<String> receive) {
        JSONObject flow=localLogin(json("op","browserStart","privateRepos",full,"notifications",notices));
        if(!flow.optBoolean("ok")) {
            Toast.makeText(this,flow.optString("error"),Toast.LENGTH_LONG).show();return;
        }
        browserSession=flow.optString("session");
        String session=browserSession;
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle("等待 GitHub 授权")
            .setMessage("请在 github.com 核对账号和权限。完成后会自动验证并保存账号。\n\n授权服务  "+loginConfig.optString("origin"))
            .setPositiveButton("重新打开网页",null).setNegativeButton("取消",null).show();
        Runnable launch=()->chooseLoginBrowser(flow.optString("url"));
        dialog.getButton(-1).setOnClickListener(v->launch.run());
        View timer=dialog.getWindow().getDecorView();
        Runnable poll=new Runnable() {
            public void run() {
                if(!dialog.isShowing() || !session.equals(browserSession) || isDestroyed())return;
                MainActivity.this.run(route,json("op","browserPoll","session",session),r->{
                    if(!dialog.isShowing() || !session.equals(browserSession))return;
                    if(r.optBoolean("pending")) {timer.postDelayed(this,500);return;}
                    dialog.dismiss();
                    if(r.optBoolean("ok"))receive.accept(r.optString("token"));
                    else new AlertDialog.Builder(MainActivity.this).setTitle("登录未完成")
                        .setMessage(r.optString("error")+"。可重试或选择设备码登录。")
                        .setPositiveButton("关闭",null).show();
                });
            }
        };
        dialog.setOnDismissListener(d->{
            timer.removeCallbacks(poll);
            if(session.equals(browserSession))cancelBrowser();
        });
        launch.run();timer.post(poll);
    }

    static String deviceClient(boolean auto,String preset,String saved) {
        return (auto && !preset.isEmpty()) || saved.isEmpty() ? preset : saved;
    }
    private void oauth(JSONObject route,boolean expanded,boolean notices,boolean auto,Consumer<String> receive) {
        LinearLayout panel=box(false);panel.setPadding(dp(18),0,dp(18),0);
        String preset=loginConfig.optString("client");
        String configured=deviceClient(auto,preset,getPreferences(0).getString("client",""));
        boolean quick=auto && !configured.isEmpty();
        panel.addView(label(configured.isEmpty()?"此版本尚未绑定应用。首次设置需填写启用 Device Flow 的公开 Client ID。不要输入 GitHub 密码或 Client Secret。":"在 GitHub 官网输入设备码并核对账号。密码和二次验证只在官网填写。",14,MUTED,false));
        EditText client=input(panel,"OAuth Client ID",configured,false);
        if(configured.isEmpty())panel.addView(button("在 GitHub 注册 OAuth App",()->browser("https://github.com/settings/applications/new")));
        CheckBox full=new CheckBox(this);full.setText("额外授予 repo 读写和 notifications 权限");
        full.setChecked(expanded);panel.addView(full);
        CheckBox inbox=new CheckBox(this);inbox.setText("仅追加通知权限");inbox.setChecked(notices);panel.addView(inbox);
        inbox.setEnabled(!expanded);
        full.setOnCheckedChangeListener((v,on)->{if(on)inbox.setChecked(false);inbox.setEnabled(!on);});
        if(quick) {
            client.setVisibility(View.GONE);full.setVisibility(View.GONE);inbox.setVisibility(View.GONE);
            panel.addView(label(expanded?"申请权限 · 个人资料、仓库读写和通知":
                notices?"申请权限 · 个人资料和通知":"申请权限 · 只读个人资料",14,INK,false));
        }
        TextView code=label("",24,BLUE,true);code.setGravity(Gravity.CENTER);panel.addView(code);
        TextView copy=button("复制设备码",()->{});copy.setVisibility(View.GONE);panel.addView(copy);
        TextView info=label("默认仅申请 read:user。请在官网确认应用名称。",14,INK,false);panel.addView(info);
        ScrollView frame=new ScrollView(this);frame.addView(panel);
        AlertDialog d=new AlertDialog.Builder(this).setTitle(configured.isEmpty()?"首次设置 GitHub 登录":"设备码登录").setView(frame)
            .setPositiveButton("获取设备码",null).setNegativeButton("取消",null).create();
        d.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        d.show();
        class Device implements Runnable {
            String id,device;long end;int delay;
            void error(String message) {
                copy.setVisibility(View.GONE);code.setText("");info.setText(message);client.setEnabled(true);full.setEnabled(true);inbox.setEnabled(!full.isChecked());
                d.getButton(-1).setText("重新获取");d.getButton(-1).setEnabled(true);device=null;
            }
            void start() {
                if(device!=null){
                    if(android.os.SystemClock.elapsedRealtime()>=end){error("设备码已过期");return;}
                    chooseLoginBrowser("https://github.com/login/device");return;
                }
                id=client.getText().toString().trim();
                client.setEnabled(false);full.setEnabled(false);inbox.setEnabled(false);d.getButton(-1).setEnabled(false);
                info.setText("正在请求设备码…");
                runRequest(json("op","deviceStart","client",id,"privateRepos",full.isChecked(),"notifications",inbox.isChecked()),r->{
                    device=r.optString("device");delay=r.optInt("interval");end=android.os.SystemClock.elapsedRealtime()+r.optLong("expires")*1000;
                    if(!quick)getPreferences(0).edit().putString("client",id).apply();
                    code.setText(r.optString("code"));
                    copy.setVisibility(View.VISIBLE);
                    info.setText("客户端连接："+AccountPicker.route(route)+"。浏览器使用自己的代理。请在 github.com/login/device 核对账号后输入设备码，勿转发。");
                    d.getButton(-1).setText("打开 GitHub");d.getButton(-1).setEnabled(true);
                    code.postDelayed(this,delay*1000L);
                });
            }
            void runRequest(JSONObject q,Consumer<JSONObject> cb) {
                MainActivity.this.run(route,q,r->{
                    if(!d.isShowing())return;
                    if(!r.optBoolean("ok"))error(r.optString("error"));else cb.accept(r);
                });
            }
            public void run() {
                if(!d.isShowing() || isDestroyed())return;
                if(android.os.SystemClock.elapsedRealtime()>=end){error("设备码已过期");return;}
                runRequest(json("op","devicePoll","client",id,"device",device,"interval",delay),r->{
                    if(r.optBoolean("pending")){
                        delay=r.optInt("interval");code.postDelayed(this,delay*1000L);
                    } else {d.dismiss();receive.accept(r.optString("token"));}
                });
            }
        }
        Device device=new Device();
        copy.setFilterTouchesWhenObscured(true);
        copy.setOnClickListener(v->{
            if(!d.isShowing() || device.device==null || code.length()==0)return;
            if(android.os.SystemClock.elapsedRealtime()>=device.end){copy.setVisibility(View.GONE);info.setText("设备码已过期");return;}
            try {
                getSystemService(android.content.ClipboardManager.class).setPrimaryClip(deviceClip(code.getText().toString()));
                info.setText("已复制设备码。仅在 github.com/login/device 粘贴，请勿转发。");
            } catch(RuntimeException e){info.setText("无法写入剪贴板，请手动输入设备码。");}
        });
        d.getButton(-1).setOnClickListener(v->device.start());
        d.setOnDismissListener(v->code.removeCallbacks(device));
        if(quick)device.start();
    }
    static android.content.ClipData deviceClip(String userCode) {
        android.content.ClipData data=android.content.ClipData.newPlainText("MyGitHub",userCode);
        android.os.PersistableBundle flags=new android.os.PersistableBundle();
        flags.putBoolean("android.content.extra.IS_SENSITIVE",true);
        data.getDescription().setExtras(flags);
        return data;
    }
    private static boolean unchangedConnection(JSONObject a,JSONObject b) {
        for(String key:new String[]{"id","token","mode","host","port","user","password","sshRepo","sshKey","sshCert","sshPass"})
            if(!a.optString(key).equals(b.optString(key)))return false;
        return true;
    }
    private void edit(JSONObject old) {edit(old,false);}
    private void edit(JSONObject old,boolean quickLogin) {edit(old,quickLogin,null);}
    private void edit(JSONObject old,boolean quickLogin,JSONObject restored) {
        boolean adding = old==null;
        JSONObject p = restored!=null?restored:adding ? new JSONObject() : old;
        LinearLayout fields = box(false); fields.setPadding(dp(20),0,dp(20),0);
        LinearLayout web=box(false);fields.addView(web);
        TextView oauthButton=button("用 GitHub 账号登录",()->{});
        paint(oauthButton,ACTION);oauthButton.setTextColor(Color.WHITE);web.addView(oauthButton);
        boolean webEnabled=!loginConfig.optString("origin").isEmpty();
        CheckBox extra=new CheckBox(this);extra.setText("另授予仓库读写和通知权限");web.addView(extra);
        CheckBox inbox=new CheckBox(this);inbox.setText("仅追加通知权限");web.addView(inbox);
        extra.setOnCheckedChangeListener((v,on)->{if(on)inbox.setChecked(false);inbox.setEnabled(!on);});
        TextView deviceButton=button("设备码登录与设置",()->{});web.addView(deviceButton);
        web.addView(label("账号密码仅在官网输入。也可在下方使用 Token。",13,MUTED,false));
        EditText token = input(web,"个人访问令牌（PAT）",p.optString("token"),true);
        CheckBox ssh=new CheckBox(this);ssh.setText("通过 SSH 访问 Git 仓库");fields.addView(ssh);
        LinearLayout git=box(false);fields.addView(git);
        git.addView(label("仅查看指定仓库的分支。私钥、口令和证书会一起加密保存在本机。",13,MUTED,false));
        EditText repo=input(git,"仓库 owner/repo",p.optString("sshRepo"),false);
        String[] files={p.optString("sshKey"),p.optString("sshCert")};
        TextView key=button(files[0].isEmpty()?"选择 SSH 私钥":"已选择私钥 · 更换",()->{});
        TextView cert=button(files[1].isEmpty()?"选择 SSH 证书（可选）":"已选择证书 · 更换",()->{});
        key.setOnClickListener(v->pick(value->{files[0]=value;key.setText("已选择私钥 · 更换");}));
        cert.setOnClickListener(v->pick(value->{files[1]=value;cert.setText("已选择证书 · 更换");}));
        git.addView(key);
        EditText phrase=input(git,"私钥口令（可选）",p.optString("sshPass"),true);
        git.addView(cert);
        TextView clear=button("清除证书",()->{files[1]="";cert.setText("选择 SSH 证书（可选）");});
        git.addView(clear);
        git.setVisibility(View.GONE);
        ssh.setOnCheckedChangeListener((v,on)->{
            web.setVisibility(on?View.GONE:View.VISIBLE);git.setVisibility(on?View.VISIBLE:View.GONE);
        });
        ssh.setChecked(p.has("sshRepo"));
        if(!adding || restored!=null) ssh.setVisibility(View.GONE);
        String[] modes={"direct","http","socks5"};
        Spinner mode=new Spinner(this);
        mode.setAdapter(new ArrayAdapter<>(this,android.R.layout.simple_spinner_dropdown_item,new String[]{"直连","HTTP 代理","SOCKS5 代理"}));
        mode.setSelection(Math.max(0,Arrays.asList(modes).indexOf(p.optString("mode"))));
        fields.addView(mode,new LinearLayout.LayoutParams(-1,dp(48)));
        LinearLayout proxy=box(false); fields.addView(proxy);
        EditText host=input(proxy,"主机名或 IP",p.optString("host"),false);
        EditText port=input(proxy,"端口",p.optInt("port")==0?"":p.optString("port"),false);
        port.setInputType(InputType.TYPE_CLASS_NUMBER);
        EditText user=input(proxy,"代理用户名（可选）",p.optString("user"),false);
        EditText pass=input(proxy,"代理密码",p.optString("password"),true);
        mode.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){
            public void onItemSelected(AdapterView<?> v, View view,int i,long id){proxy.setVisibility(i==0?View.GONE:View.VISIBLE);}
            public void onNothingSelected(AdapterView<?> v){}
        });
        TextView library=button("从代理库选择",()->proxies.show(route->{
            mode.setSelection("http".equals(route.optString("mode"))?1:2);
            host.setText(route.optString("host"));port.setText(route.optString("port"));
            user.setText(route.optString("user"));pass.setText(route.optString("password"));
        }));
        fields.addView(library);
        EditText group=input(fields,"分组（可选）",p.optString("group"),false);
        EditText note=input(fields,"账号备注（可选）",p.optString("note"),false);
        TextView info=label("保存前会验证身份。留空 Token 可先测试网络。浏览器使用自己的网络。",13,MUTED,false); fields.addView(info);
        ScrollView frame=new ScrollView(this); frame.addView(fields);
        AlertDialog d=new AlertDialog.Builder(this).setTitle(restored!=null?"恢复 · "+display(p):adding?"添加账号":display(p))
            .setView(frame).setPositiveButton("保存",null).setNegativeButton("取消",null)
            .setNeutralButton("测试连接",null).create();
        if(!adding && restored==null) fields.addView(button("移除本机账号",()->new AlertDialog.Builder(this)
            .setMessage("从本机移除 "+display(p)+"？").setNegativeButton("取消",null)
            .setPositiveButton("移除",(x,i)->{
                if((places!=null && !places.remove(p.optString("id"))) || !vault.remove(p.optString("id"))) { info.setText("无法删除"); return; }
                profiles.remove(p); workspace.forget(p); d.dismiss(); if(active==p)select(null);
            }).show()));
        d.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        d.show();
        d.setOnDismissListener(x->picked=null);
        View[] controls={ssh,repo,key,cert,clear,phrase,oauthButton,deviceButton,extra,inbox,token,mode,host,port,user,pass,library,group,note};
        for(int which:new int[]{-1,-3,0,1}) (which==0?oauthButton:which==1?deviceButton:d.getButton(which)).setOnClickListener(v->{
            int pos=mode.getSelectedItemPosition(), number=0;
            if(pos!=0) try {number=Integer.parseInt(port.getText().toString());}
            catch(NumberFormatException e){info.setText("请输入代理端口");return;}
            JSONObject candidate=json("token",token.getText().toString().trim(),"mode",modes[pos],"port",number,
                "host",pos==0?"":host.getText().toString().trim(),"user",pos==0?"":user.getText().toString(),
                "password",pos==0?"":pass.getText().toString(),"id",p.optString("id"),
                "group",group.getText().toString().trim(),"note",note.getText().toString().trim());
            if(ssh.isChecked()) {
                candidate.remove("token");
                try {
                    candidate.put("sshRepo",repo.getText().toString().trim()).put("sshKey",files[0])
                        .put("sshCert",files[1]).put("sshPass",phrase.getText().toString());
                } catch(JSONException e) {info.setText("档案格式错误");return;}
            }
            if(which==-1 && !adding && restored==null && unchangedConnection(p,candidate)) {
                try {
                    JSONObject updated=new JSONObject(old.toString()).put("note",candidate.optString("note"))
                        .put("group",candidate.optString("group"));
                    vault.save(updated);
                    profiles.set(profiles.indexOf(old),updated);
                    d.dismiss();
                    if(old==active)select(updated);
                } catch(Exception e){info.setText("无法保存备注和分组");}
                return;
            }
            if(which>=0) {
                candidate.remove("token");
                Consumer<String> receive=value->{
                    if(!d.isShowing() || isDestroyed())return;
                    token.setText(value);d.getButton(-1).performClick();
                };
                if(which==0 && webEnabled)webLogin(candidate,extra.isChecked(),inbox.isChecked(),receive);
                else oauth(candidate,extra.isChecked(),inbox.isChecked(),which==0,receive);
                return;
            }
            boolean probe=which==-3 && !ssh.isChecked() && candidate.optString("token").isEmpty();
            JSONObject connection=probe?json("mode",modes[pos],"port",number,"host",candidate.optString("host"),
                "user",candidate.optString("user"),"password",candidate.optString("password")):candidate;
            for(View field:controls) field.setEnabled(false);
            info.setText(probe?"正在测试 GitHub API 连接…":"正在验证连接…");
            d.getButton(-1).setEnabled(false); d.getButton(-3).setEnabled(false);
            run(connection,req(probe?"routeCheck":"check"),r->{
                if(!d.isShowing()) return;
                for(View field:controls) field.setEnabled(true);
                inbox.setEnabled(!extra.isChecked());
                d.getButton(-1).setEnabled(true); d.getButton(-3).setEnabled(true);
                if(!r.optBoolean("ok")){info.setText(r.optString("error"));return;}
                if(probe){info.setText("已连通 GitHub API  ·  "+r.optLong("ms")+" ms");return;}
                info.setText((ssh.isChecked()?"":"@")+r.optString("login")+"  ·  已连接  "+r.optLong("ms")+" ms");
                if(which==-3) return;
                try {
                    if(restored!=null && !sameIdentity(restored,r)) {
                        info.setText("验证结果与备份账号不同，未保存。");return;
                    }
                    if(!adding && !old.getString("id").equals(r.getString("id"))) {
                        token.setText(old.optString("token"));
                        info.setText("登录的账号与当前档案不同。请切换浏览器账号或单独添加。");return;
                    }
                    candidate.put("id",r.getString("id")); candidate.put("login",r.getString("login"));
                    for(JSONObject other:profiles) if(other!=old && other.optString("id").equals(r.optString("id"))) {
                        info.setText("此账号已存在，请切换到该账号编辑");return;
                    }
                    vault.save(candidate);
                    profiles.remove(old);profiles.add(candidate); d.dismiss(); select(candidate);
                } catch(Exception e) {info.setText("无法安全保存账号");}
            });
        });
        if(quickLogin)oauthButton.performClick();
    }
    private void remember() {
        if(active==null || history.isEmpty() || !profiles.contains(active))return;
        filePane.remember();
        try {
            if(wide && homeScroll.getVisibility()==View.VISIBLE)history.peek().put("placesY",homeScroll.getScrollY());
            if(document==history.peek())document.put("readingY",(wide?preview:scroll).getScrollY());
            else if(list.getChildCount()>0)history.peek().put("scroll",scroll.getScrollY());
        } catch(JSONException ignored) {}
        workspace.forProfile(active).activeTab=tab;
    }
    private void switchTab(int index) {
        if(active==null)return;
        remember();
        tab=index;
        history=workspace.forProfile(active).history(tab);
        for(int i=0;i<nav.getChildCount();i++) {
            TextView item=(TextView)nav.getChildAt(i);
            item.setTextColor(i==index?BLUE:MUTED);
            item.setSelected(i==index);
            int icon=new int[]{R.drawable.tab_home,R.drawable.tab_inbox,R.drawable.tab_explore,R.drawable.tab_profile}[i];
            android.graphics.drawable.Drawable glyph=getDrawable(icon).mutate();
            glyph.setTint(i==index?BLUE:MUTED);
            GradientDrawable pill=new GradientDrawable();pill.setCornerRadius(dp(18));pill.setColor(i==index?TINT:Color.TRANSPARENT);
            android.graphics.drawable.LayerDrawable tile=new android.graphics.drawable.LayerDrawable(
                new android.graphics.drawable.Drawable[]{pill,glyph});
            tile.setLayerInset(1,dp(19),dp(5),dp(19),dp(5));tile.setBounds(0,0,dp(60),dp(32));
            item.setCompoundDrawablesRelative(null,tile,null,null);
        }
        if(history.isEmpty())history.push(req(new String[]{"home","inbox","explore","profile"}[tab]));
        refresh();
    }
    private void shortcut(String title,String hint,Runnable open) {
        LinearLayout card=box(false);paint(card,SURFACE);
        TextView name=label(title+"   ›",16,INK,true);
        if(title.contains("/"))IdentityIcon.attach(name,title,true);
        card.addView(name);
        if(!hint.isEmpty())card.addView(label(hint,13,MUTED,false));
        card.setMinimumHeight(dp(48));card.setGravity(Gravity.CENTER_VERTICAL);
        card.setFocusable(true);card.setOnClickListener(v->open.run());
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);
        lp.setMargins(dp(5),0,dp(5),dp(8));list.addView(card,lp);
    }
    private ImageButton iconAction(int icon,String label,Runnable action) {
        ImageButton button=new ImageButton(this);button.setImageResource(icon);button.setColorFilter(BLUE);
        button.setContentDescription(label);button.setTooltipText(label);button.setTag("toolbar:"+label);
        button.setBackgroundResource(android.R.drawable.list_selector_background);
        button.setOnClickListener(v->action.run());top.addView(button,dp(48),dp(48));return button;
    }
    private void toolbar(String op) {
        boolean home=op.equals("home"),web=active!=null && !active.has("sshRepo");
        appTitle.setText(switch(op){case "home"->"首页";case "profile"->"我的";case "explore"->"探索";
            case "inbox"->"消息";default->"MyGitHub";});
        findRepo.setVisibility(web && history.size()==1?View.VISIBLE:View.GONE);
        createIssue.setVisibility(web && home?View.VISIBLE:View.GONE);
        bar.setVisibility(home?View.GONE:View.VISIBLE);
        ((View)top.getParent()).setBackgroundColor(home?SURFACE:BG);
        if(wide) {
            boolean split=home && web;
            preview.setVisibility(split?View.GONE:View.VISIBLE);
            homeScroll.setVisibility(split?View.VISIBLE:View.GONE);
            homePlaces.removeAllViews();
        }
    }
    void appearance() {
        if(styles==null || styles.length()==0){toast("暂时无法读取配色");return;}
        LinearLayout panel=box(false);panel.setPadding(dp(12),dp(8),dp(12),dp(8));
        ScrollView scroll=new ScrollView(this);scroll.addView(panel);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle("界面风格").setView(scroll)
            .setNegativeButton("取消",null).create();
        LinearLayout row=null;
        for(int i=0;i<styles.length();++i) {
            if(i%3==0){row=box(true);panel.addView(row);}
            int index=i;
            JSONObject colors=styles.optJSONObject(i);
            String name=colors.optString("name");
            TextView cell=button(name,()->{
                dialog.dismiss();
                if(style==index)return;
                getPreferences(0).edit().putInt("style",index).apply();
                recreate();
            });
            cell.setSelected(i==style);cell.setTag("style-"+i);
            cell.setTextColor(Color.BLACK|colors.optInt("link"));
            cell.setPadding(dp(4),dp(8),dp(4),dp(8));
            cell.setText((i==style?"✓ ":"")+name);
            GradientDrawable background=new GradientDrawable();
            background.setColor(Color.BLACK|colors.optInt("selection"));
            background.setCornerRadius(dp(10));
            if(i==style)background.setStroke(dp(2),BLUE);
            cell.setBackground(background);
            LinearLayout.LayoutParams params=stretch();
            params.setMargins(dp(3),dp(3),dp(3),dp(3));row.addView(cell,params);
        }
        panel.addView(label("点选即保存，明暗跟随系统。",13,MUTED,false));
        dialog.show();
    }
    private void showOptions() {
        PopupMenu menu=new PopupMenu(this,options);
        menu.getMenu().add("切换或添加账号").setOnMenuItemClickListener(i->{choose();return true;});
        if(active!=null)menu.getMenu().add("账号设置").setOnMenuItemClickListener(i->{edit(active);return true;});
        menu.getMenu().add("界面风格").setOnMenuItemClickListener(i->{appearance();return true;});
        menu.getMenu().add("代理管理").setOnMenuItemClickListener(i->{proxies.show(null);return true;});
        if(active!=null && !active.has("sshRepo"))
            menu.getMenu().add("授权其他应用").setOnMenuItemClickListener(i->{authorize();return true;});
        menu.show();
    }
    private void newIssue() {
        JSONObject owner=active;
        LinkedHashSet<String> recent=new LinkedHashSet<>();
        if(places!=null)for(String group:new String[]{"pins","recent"})recent.addAll(places.list(owner.optString("id"),group));
        AutoCompleteTextView repo=new AutoCompleteTextView(this);
        repo.setHint("owner/repository");repo.setSingleLine();repo.setThreshold(1);repo.setSaveEnabled(false);
        repo.setAdapter(new ArrayAdapter<>(this,android.R.layout.simple_dropdown_item_1line,new ArrayList<>(recent)));
        repo.setOnClickListener(v->{if(!recent.isEmpty())repo.showDropDown();});
        LinearLayout panel=box(false);panel.setPadding(dp(20),dp(8),dp(20),0);panel.addView(repo);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle("新建 Issue · "+display(owner)).setView(panel)
            .setPositiveButton("继续",null).setNegativeButton("取消",null).show();
        dialog.getButton(-1).setOnClickListener(v->{
            String name=repo.getText().toString().trim();
            if(!name.matches("[a-zA-Z0-9-]+/[a-zA-Z0-9_.-]+") || name.endsWith("/.") || name.endsWith("/..")) {
                repo.setError("请输入所有者和仓库名，例如 octo-lab/desktop");return;
            }
            dialog.dismiss();
            if(owner==active)compose(json("op","createIssue","repo",name));
        });
    }
    private void workHome() {
        HomePanel work=new HomePanel(list,INK,MUTED,divider);
        work.section("我的工作");
        work.action(R.drawable.home_issues,"Issues",()->home(req("issues")));
        work.action(R.drawable.home_pulls,"Pull requests",()->home(req("pulls")));
        work.action(R.drawable.home_repos,"我的仓库",()->home(req("repos")));
        work.action(R.drawable.home_stars,"已加星仓库",()->home(req("stars")));
        if(places==null)return;
        HomePanel favorites=wide?new HomePanel(homePlaces,INK,MUTED,divider):work;
        Consumer<String> open=name->home(json("op","repo","repo",name));
        String id=active.optString("id");
        favorites.repositories("置顶仓库",places.list(id,"pins"),open,true);
        favorites.repositories("最近访问",places.list(id,"recent"),open,false);
        if(wide) {
            JSONObject page=history.peek();
            homeScroll.post(()->{if(history.peek()==page)homeScroll.scrollTo(0,page.optInt("placesY"));});
        }
    }
    private void savePlace(String repo,boolean toggle) {
        try {places.update(active.optString("id"),repo,toggle);}
        catch(Exception e){toast("未能保存本机仓库记录");}
    }
    private void dashboard(String op) {
        boolean git=active.has("sshRepo");
        status.setText(AccountPicker.subtitle(active));
        list.removeAllViews();
        if(op.equals("home")) {
            if(git)shortcut("SSH 分支",active.optString("sshRepo"),()->home(req("repos")));
            else workHome();
        } else if(op.equals("explore")) {
            list.addView(label("探索",24,INK,true));
            shortcut("搜索 GitHub","按仓库名称或关键词查找",this::search);
            shortcut("已加星仓库","",()->home(req("stars")));
        } else {
            TextView identity=label(display(active),24,INK,true);
            IdentityIcon.attach(identity,active.optString("login"),false);list.addView(identity);
            shortcut("切换或添加账号",profiles.size()+" 个本机档案",this::choose);
            shortcut("账号设置","备注、分组、凭据与连接测试",()->edit(active));
            shortcut("界面风格","15 套配色，明暗跟随系统",this::appearance);
            shortcut("代理管理","配置并单独测试 HTTP 和 SOCKS5",()->proxies.show(null));
            if(!git)shortcut("授权其他应用","在 GitHub 官网确认账号和权限",this::authorize);
            shortcut("WebDAV 同步","上传合并或下载核对加密档案",this::webdav);
            shortcut("恢复加密 ZIP","选择档案并重新验证身份",this::importZip);
            shortcut("导出加密 ZIP","备份本机全部档案",()->exportZip(profiles,this::saveZip));
        }
        if(wide)detail.display("选择左侧的项目继续浏览",false);
    }
    private Runnable draft(EditText editor,JSONObject target,String field) {
        Map<String,String> drafts=workspace.forProfile(active).drafts;
        String key=Workspace.draftKey(target,field);
        editor.setText(drafts.getOrDefault(key,""));
        editor.setSelection(editor.length());
        editor.addTextChangedListener(new TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){}
            public void afterTextChanged(Editable text) {
                if(text.length()==0)drafts.remove(key);
                else drafts.put(key,text.toString());
            }
        });
        return ()->drafts.remove(key);
    }
    private void mutate(JSONObject next) {mutate(next,"");}
    private void mutate(JSONObject next,String original) {
        JSONObject owner=active;
        String prompt=next.optString("input"),verb=next.optString("label");
        String who=display(owner)+"  →  "+next.optString("target");
        LinearLayout panel=box(false);
        panel.setPadding(dp(12),dp(8),dp(12),0);
        panel.addView(label(who,15,BLUE,true));
        OperationForm form=new OperationForm(this,next,original,workspace.forProfile(owner).drafts);
        panel.addView(form);
        TextView message=label(prompt.isEmpty()?"":"草稿将在本次使用期间保留",14,MUTED,false);panel.addView(message);
        ScrollView frame=new ScrollView(this);frame.addView(panel);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(verb).setView(frame)
            .setNegativeButton("取消",null).setPositiveButton("继续",null).show();
        dialog.getButton(-1).setOnClickListener(v->{
            JSONObject q;
            try {q=form.request(owner.optString("id"));}
            catch(IllegalArgumentException e){message.setText(e.getMessage());return;}
            new AlertDialog.Builder(this).setTitle("确认"+verb+"？").setMessage(who+form.summary(q))
                .setNegativeButton("取消",null).setPositiveButton("确认",(d,i)->{
                    if(active!=owner || !dialog.isShowing())return;
                    message.setText("正在核对账号并提交…");
                    dialog.setCancelable(false);dialog.getButton(-1).setEnabled(false);dialog.getButton(-2).setEnabled(false);
                    form.busy(true);
                    run(owner,q,r->{
                        if(owner!=active || !dialog.isShowing())return;
                        if(!r.optBoolean("ok")){
                            dialog.setCancelable(true);dialog.getButton(-1).setEnabled(true);dialog.getButton(-2).setEnabled(true);
                            if(r.has("completed")) {
                                dialog.dismiss();toast(r.optString("error"));refresh();return;
                            }
                            form.busy(false);message.setText(r.optString("error")+"。如连接中断，请先核对结果。");return;
                        }
                        form.clear();dialog.dismiss();
                        String commit=r.optString("commit");
                        toast(commit.isEmpty()?"已提交 · "+verb:"已提交 · "+commit.substring(0,Math.min(commit.length(),10)));
                        remember();
                        if("read".equals(next.optString("action")))history.peek().remove("thread");
                        if("cancel".equals(next.optString("action")) || "rerun".equals(next.optString("action")) || "dispatch".equals(next.optString("action")))back();
                        else refresh();
                    });
                }).show();
        });
    }
    private void compose(JSONObject next) {
        LinearLayout panel=box(false);panel.setPadding(dp(18),dp(10),dp(18),dp(10));
        String who="@"+active.optString("login")+"  →  "+next.optString("repo");
        panel.addView(label(who,15,BLUE,true));
        EditText title=input(panel,"标题","",false);
        EditText body=new EditText(this);body.setHint("问题描述");body.setMinLines(4);body.setGravity(Gravity.TOP);
        body.setSaveEnabled(false);panel.addView(body);
        Runnable clearTitle=draft(title,next,"title"),clearBody=draft(body,next,"body");
        TextView result=label("草稿将在本次使用期间保留",13,MUTED,false);panel.addView(result);
        ScrollView frame=new ScrollView(this);frame.addView(panel);
        AlertDialog editor=new AlertDialog.Builder(this).setTitle("新建 Issue").setView(frame)
            .setPositiveButton("发布 Issue",null).setNegativeButton("取消",null).show();
        editor.getButton(-1).setOnClickListener(v->new AlertDialog.Builder(this).setTitle("确认发布？")
            .setMessage(who+"\n"+title.getText()).setNegativeButton("取消",null).setPositiveButton("发布",(d,i)->{
                JSONObject q=json("op","createIssue","repo",next.optString("repo"),"confirmedId",active.optString("id"),
                                  "title",title.getText().toString(),"body",body.getText().toString());
                editor.setCancelable(false);editor.getButton(-1).setEnabled(false);editor.getButton(-2).setEnabled(false);
                title.setEnabled(false);body.setEnabled(false);result.setText("正在提交…");
                run(active,q,r->{
                    if(r.optBoolean("ok")) {
                        clearTitle.run();clearBody.run();editor.dismiss();
                        new AlertDialog.Builder(this).setTitle("Issue 已发布").setMessage(r.optString("url"))
                            .setPositiveButton("关闭",null).show();
                    } else {
                        editor.setCancelable(true);editor.getButton(-1).setEnabled(true);editor.getButton(-2).setEnabled(true);
                        title.setEnabled(true);body.setEnabled(true);
                        result.setText(r.optString("error")+"。若网络中断，请先确认是否已发布。");
                    }
                });
            }).show());
    }
    private void search(){
        EditText term=new EditText(this); term.setSingleLine(); term.setHint("仓库名称或关键词");
        new AlertDialog.Builder(this).setTitle("搜索 GitHub").setView(term).setPositiveButton("搜索",(d,i)->{
            String s=term.getText().toString().trim(); if(!s.isEmpty()) home(json("op","search","query",s));
        }).setNegativeButton("取消",null).show();
    }
    private void home(JSONObject q){ if(active==null){choose();return;} remember(); history.push(q); refresh(); }
    private void showPreview(CharSequence text,boolean code){
        previewRevision++;
        if (wide) {
            detail.display(text,code); preview.scrollTo(0,0);
        } else {
            TextView t=label(text,14,INK,false); t.setTextIsSelectable(true);
            if(code) t.setTypeface(Typeface.MONOSPACE);
            list.addView(t); scroll.scrollTo(0,0);
        }
    }
    private void clearRibbon() {
        actions.removeAllViews();ribbon.setVisibility(View.GONE);ribbon.scrollTo(0,0);
    }
    private void repositoryTabs(JSONObject q) {
        String repo=q.optString("repo"),op=q.optString("op");
        if(repo.isEmpty())return;
        String[] kinds={"repo","files","issues","pulls","actions","releases","repoTools"};
        String[] names={"概览","代码","Issues","PR","Actions","版本","仓库操作"};
        if(!Arrays.asList(kinds).contains(op))return;
        JSONObject parent=null;
        for(JSONObject page:history)if("repo".equals(page.optString("op")) && repo.equals(page.optString("repo"))) {
            parent=page;break;
        }
        if(parent==null)return;
        JSONObject overview=parent;
        ribbon.setVisibility(View.VISIBLE);
        for(int i=0;i<kinds.length;i++) {
            String kind=kinds[i];
            TextView tab=button(names[i],()->{
                if(history.peek()!=q || kind.equals(op))return;
                remember();
                while(history.peek()!=overview)history.pop();
                if(!kind.equals("repo"))history.push(json("op",kind,"repo",repo,"ref",overview.optString("ref")));
                refresh();
            });
            actions.addView(tab);
            if(kind.equals(op)) {
                paint(tab,TINT);tab.setSelected(true);
                ribbon.post(()->{if(q==history.peek())ribbon.scrollTo(Math.max(0,tab.getLeft()-dp(72)),0);});
            } else tab.setTextColor(MUTED);
        }
    }
    private void openReader(JSONObject content,JSONObject page) {
        String raw=content.optString("text");
        JSONArray parts=content.optJSONArray("runs");
        boolean markdown=parts!=null && parts.length()>0;
        boolean source=!markdown || page.optBoolean("source");
        SourceView view=wide?detail:new SourceView(this,INK,MUTED);
        if(!wide)list.addView(view);
        view.setTag(null);
        ScrollView container=wide?preview:scroll;
        view.display(source?Preview.format(raw,page.optString("op"),BLUE):Preview.runs(parts,BLUE),source);
        clearRibbon();ribbon.setVisibility(View.VISIBLE);
        if(markdown)actions.addView(button(source?"预览":"源码",()->{
            try {page.put("source",!source).put("readingY",0);}catch(JSONException ignored){}
            if(!wide)list.removeView(view);
            openReader(content,page);container.scrollTo(0,0);
        }));
        JSONObject edit=content.optJSONObject("edit");
        if(edit!=null)actions.addView(button("编辑",()->mutate(edit,raw)));
        actions.addView(button("查找",()->locate(view,container,false)));
        if(source)actions.addView(button("跳行",()->locate(view,container,true)));
        actions.addView(button("复制原文",()->{
            android.content.ClipboardManager clip=getSystemService(android.content.ClipboardManager.class);
            try {
                clip.setPrimaryClip(android.content.ClipData.newPlainText("MyGitHub",raw));
                toast("已复制原文");
            } catch(RuntimeException e){toast("内容过长，请选择部分文字复制");}
        }));
    }
    private void locate(SourceView view,ScrollView container,boolean line) {
        EditText term=new EditText(this);term.setSingleLine();
        if(line)term.setInputType(InputType.TYPE_CLASS_NUMBER);
        else if(view.getTag() instanceof String previous)term.setText(previous);
        term.selectAll();
        new AlertDialog.Builder(this).setTitle(line?"跳转到行":"查找文字 · 再次查找可定位下一处")
            .setView(term).setNegativeButton("取消",null).setPositiveButton(line?"跳转":"查找下一个",(d,i)->{
                String needle=term.getText().toString();
                if(!line)view.setTag(needle);
                int offset=view.locate(needle,line);
                if(offset<0){toast(line?"行号超出范围":"未找到匹配文字");return;}
                Layout layout=view.getLayout();
                if(layout!=null)container.smoothScrollTo(0,Math.max(0,
                    layout.getLineTop(layout.getLineForOffset(offset))-container.getHeight()/4));
            }).show();
    }
    private void refresh() {
        if (active==null || history.isEmpty()) return;
        JSONObject q=history.peek();
        int generation=++version;
        String op=q.optString("op");
        document=null;clearRibbon();toolbar(op);
        boolean keepDirectory=wide && Workspace.sameDirectory(displayedList,q) && history.contains(displayedList);
        if(!keepDirectory){filePane.clear();scroll.setVisibility(View.VISIBLE);}
        tools.setVisibility(history.size()>1?View.VISIBLE:View.GONE);
        ((TextView)tools.getChildAt(1)).setText(q.optString("repo","工作区"));
        if(op.equals("home") || op.equals("profile") || op.equals("explore")) {
            displayedList=null;dashboard(op);scroll.post(()->{if(q==history.peek())scroll.scrollTo(0,q.optInt("scroll"));});return;
        }
        status.setText("正在加载…");
        if(!keepDirectory) {
            list.removeAllViews();displayedList=null;
        }
        if (wide) detail.display("选择条目查看详情",false);
        if(op.equals("repo") && places!=null)try {
            q.put("pinned",places.list(active.optString("id"),"pins").stream().anyMatch(q.optString("repo")::equalsIgnoreCase));
        } catch(JSONException ignored) {}
        run(active,q,r->{
            if(generation!=version || history.peek()!=q)return;
            if(!r.optBoolean("ok")) {
                status.setText(r.optString("error"));
                if(op.equals("inbox"))shortcut("检查通知权限","OAuth 需要 notifications 权限。也可使用具备相应权限的经典 PAT。",()->edit(active));
                return;
            }
            if(r.has("viewedHead")) {
                for(JSONObject parent:history) {
                    if("diff".equals(parent.optString("op")))continue;
                    if("pull".equals(parent.optString("op")) && parent.optString("repo").equals(q.optString("repo")) &&
                       parent.optString("number").equals(q.optString("number"))) {
                        try {parent.put("viewedHead",r.getString("viewedHead"));} catch(JSONException ignored) {}
                    }
                    break;
                }
            }
            String where=active.has("sshRepo")?"SSH · 分支":q.optString("path",q.optString("repo",q.optString("op")));
            if(!q.has("repo") && !active.has("sshRepo"))where=switch(op) {
                case "repos"->"我的仓库";case "stars"->"已加星";case "pulls"->"Pull requests";
                case "issues"->"Issues";case "inbox"->"消息";default->"搜索结果";
            };
            status.setText(where+"  ·  "+q.optString("ref","")+"  "+r.optLong("ms")+" ms"+(r.optBoolean("verified")?"  ·  Git 校验通过":""));
            if(r.has("text")) {
                boolean md=op.equals("readme") || q.optString("path").toLowerCase(Locale.ROOT).endsWith(".md");
                if(wide && list.getChildCount()==0 && !keepDirectory) {
                    list.addView(label(op.equals("log")?"任务日志":md?"文档预览":"源文件",20,INK,true));
                    list.addView(label(where,14,MUTED,false));
                    list.addView(button("返回上一级",this::back));
                }
                document=q;
                openReader(r,q);
                ScrollView reader=wide?preview:scroll;
                reader.post(()->{if(document==q && generation==version)reader.scrollTo(0,q.optInt("readingY"));});
                return;
            }
            list.removeAllViews(); displayedList=q;scroll.scrollTo(0,0);
            JSONArray items=r.optJSONArray("rows");
            if(op.equals("repo")) {
                savePlace(q.optString("repo"),false);
                try {q.put("ref",r.optString("ref"));}catch(JSONException ignored){}
            }
            repositoryTabs(q);
            if(op.equals("files")) {
                scroll.setVisibility(View.GONE);
                filePane.show(q,items,next->{
                    if(next==null || displayedList!=q)return;
                    if(q!=history.peek() && Workspace.sameDirectory(q,history.peek()))history.pop();
                    if(q!=history.peek())return;
                    remember();history.push(next);refresh();
                });
                return;
            }
            if(wide && (op.equals("issue") || op.equals("pull") || op.equals("repo"))) {
                int summary=q.has("thread")?1:0;
                JSONObject entry=items.optJSONObject(summary);
                if(entry!=null)showPreview(Preview.format("# "+entry.optString("title")+"\n\n"+entry.optString("detail"),"md",BLUE),false);
            }
            if(items.length()==0) list.addView(label("暂无内容",16,MUTED,false));
            for(int i=0;i<items.length();i++){
                JSONObject item=items.optJSONObject(i);
                LinearLayout card=box(false); paint(card, SURFACE);
                TextView title=label(item.optString("title")+(item.optJSONObject("next")==null?"":"   ›"),16, item.optJSONObject("next")==null?INK:BLUE,true);title.setMaxLines(2);
                TextView sub=label(item.optString("detail"),13,MUTED,false);sub.setMaxLines(2);
                if(item.optJSONObject("next")!=null && "repo".equals(item.optJSONObject("next").optString("op")))
                    IdentityIcon.attach(title,item.optJSONObject("next").optString("repo"),true);
                if(op.equals("diff")) {
                    String patch=item.optString("detail");
                    int limit=Math.min(2048,patch.length());
                    if(limit>0 && Character.isHighSurrogate(patch.charAt(limit-1)))limit--;
                    sub.setText(Preview.format(patch.substring(0,limit),"diff",BLUE,SURFACE!=Color.WHITE));
                    sub.setTypeface(Typeface.MONOSPACE);sub.setMaxLines(6);
                }
                if(!wide && (op.equals("issue") || op.equals("pull")) && i==(q.has("thread")?1:0)) {
                    title.setMaxLines(5);sub.setMaxLines(10);
                    sub.setText(Preview.format(item.optString("detail"),"md",BLUE));
                }
                if(op.equals("patch") && item.optJSONObject("next")!=null && item.optJSONObject("next").has("line")) {
                    JSONObject line=item.optJSONObject("next");
                    title.setText(item.optString("title").split("   ",2)[0]);title.setTextSize(13);
                    sub.setTypeface(Typeface.MONOSPACE);
                    sub.setText(Preview.format(line.optString("context"),"diff",BLUE,SURFACE!=Color.WHITE));
                    sub.setMaxLines(6);sub.setTextSize(15);
                }
                card.addView(title);card.addView(sub); card.setFocusable(true);
                card.setOnClickListener(v->{
                    JSONObject next=item.optJSONObject("next");
                    if(next!=null && "patch".equals(next.optString("op")) && op.equals("diff")) {
                        ScrollView panel=new ScrollView(this);
                        TextView patch=label(Preview.format(item.optString("detail"),"diff",BLUE,SURFACE!=Color.WHITE),14,INK,false);
                        patch.setTextIsSelectable(true);patch.setTypeface(Typeface.MONOSPACE);panel.addView(patch);
                        new AlertDialog.Builder(this).setTitle(next.optString("path")).setView(panel)
                            .setNegativeButton("关闭",null).setPositiveButton("逐行评论",(dialog,index)->{
                                if(history.peek()==q && displayedList==q)home(next);
                            }).show();
                        return;
                    }
                    if(next!=null && "pin".equals(next.optString("op"))) {
                        savePlace(q.optString("repo"),true);remember();refresh();return;
                    }
                    if(next!=null && "asset".equals(next.optString("op"))) {pickAsset(next);return;}
                    if(next!=null && "mutate".equals(next.optString("op"))) {mutate(next);return;}
                    if(next!=null && "compose".equals(next.optString("op"))) {compose(next);return;}
                    if (next!=null){
                        if(displayedList!=q)return;
                        if(q!=history.peek())return;
                        remember();
                        if(op.equals(next.optString("op")) && (op.equals("issues") || op.equals("pulls") || op.equals("inbox")) && !next.has("page")) {
                            while(!history.isEmpty() && op.equals(history.peek().optString("op")))history.pop();
                        }
                        history.push(next);refresh();
                    } else {
                        String text=item.optString("title")+"\n\n"+item.optString("detail");
                        boolean diff=op.equals("diff");
                        CharSequence content=Preview.format(text,diff?"diff":"md",BLUE,SURFACE!=Color.WHITE);
                        if(wide) showPreview(content,diff);
                        else {
                            ScrollView panel=new ScrollView(this); TextView t=label(text,15,INK,false);
                            t.setText(content);if(diff)t.setTypeface(Typeface.MONOSPACE);t.setTextIsSelectable(true);panel.addView(t);
                            new AlertDialog.Builder(this).setView(panel).setPositiveButton("关闭",null).show();
                        }
                    }
                });
                LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);lp.setMargins(dp(5),0,dp(5),dp(8));
                list.addView(card,lp);
            }
            JSONObject background=r.optJSONObject("preview");
            int revision=previewRevision;
            if(background!=null)run(active,background,readme->{
                if(generation!=version || history.peek()!=q || revision!=previewRevision || !readme.optBoolean("ok"))return;
                JSONArray runs=readme.optJSONArray("runs");
                CharSequence body=runs==null || runs.length()==0?readme.optString("text"):Preview.runs(runs,BLUE);
                if(wide)showPreview(body,false);
                else {
                    list.addView(label("README",18,INK,true));
                    TextView text=label(body,15,INK,false);text.setTextIsSelectable(true);
                    list.addView(text);
                    scroll.post(()->{
                        if(generation==version && scroll.getScrollY()<q.optInt("scroll") && !scroll.isPressed())
                            scroll.scrollTo(0,q.optInt("scroll"));
                    });
                }
            });
            scroll.post(()->{if(q==history.peek())scroll.scrollTo(0,q.optInt("scroll"));});
        });
    }
}
