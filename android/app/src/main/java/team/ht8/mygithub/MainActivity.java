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
    static native byte[] backup(byte[] profiles,byte[] password);
    static native byte[] call(byte[] profile, byte[] request, byte[] roots);
    private static final int INK=0xff17273b, MUTED=0xff526981, BLUE=0xff1055b7, BG=0xfff3f6fb;
    private final ExecutorService worker = Executors.newFixedThreadPool(3);
    private final ArrayDeque<JSONObject> history = new ArrayDeque<>();
    private final ArrayList<JSONObject> profiles = new ArrayList<>();
    private Vault vault;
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
    private int version;
    private TextView account, status, detail;
    private LinearLayout tools;
    private LinearLayout list;
    private ScrollView scroll, preview;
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
    private TextView label(String s, int size, int color, boolean strong) {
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
        super.onCreate(saved);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        wide = getResources().getConfiguration().screenWidthDp >= 720;
        loginConfig=localLogin(req("loginConfig"));
        vault = new Vault(this);
        LinearLayout root = box(false);
        root.setBackgroundColor(BG);
        root.setOnApplyWindowInsetsListener((v,i)-> {
            v.setPadding(dp(6)+i.getSystemWindowInsetLeft(),i.getSystemWindowInsetTop(),
                         dp(6)+i.getSystemWindowInsetRight(),i.getSystemWindowInsetBottom());
            return i;
        });
        LinearLayout top = box(true);
        top.addView(label("MyGitHub",20,INK,true));
        account = button("添加账号",this::choose);
        account.setMaxLines(1); account.setEllipsize(TextUtils.TruncateAt.END);
        top.addView(account,stretch());
        top.addView(button("授权",this::authorize));
        top.addView(button("设置",()->edit(active)));
        root.addView(top);
        tools = box(true);
        tools.addView(button("返回",this::back));
        tools.addView(button("仓库",()->home(req("repos"))));
        tools.addView(button("收藏",()->home(req("stars"))));
        tools.addView(button("Issues",()->home(req("issues"))));
        tools.addView(button("PR",()->home(req("pulls"))));
        tools.addView(button("消息",()->home(req("inbox"))));
        tools.addView(button("搜索",this::search));
        HorizontalScrollView nav = new HorizontalScrollView(this);
        nav.addView(tools); root.addView(nav);
        LinearLayout bar = box(true);
        status = label("",13,MUTED,false);
        status.setMaxLines(2);
        bar.addView(status,stretch()); bar.addView(button("刷新",this::refresh));
        root.addView(bar);
        LinearLayout body = box(true);
        list = box(false); scroll = new ScrollView(this); scroll.addView(list);
        body.addView(scroll,new LinearLayout.LayoutParams(wide?dp(320):-1,-1));
        if (wide) {
            detail = label("",15,INK,false); detail.setTextIsSelectable(true);
            preview = new ScrollView(this); preview.addView(detail); paint(preview,Color.WHITE);
            body.addView(preview,new LinearLayout.LayoutParams(0,-1,1));
        }
        root.addView(body,new LinearLayout.LayoutParams(-1,0,1));
        setContentView(root);
        try { profiles.addAll(vault.load()); }
        catch (Exception e) { status.setText("无法解锁本地账号，请检查系统密钥库"); return; }
        String last = saved == null ? getPreferences(0).getString("last","") : saved.getString("id","");
        JSONObject selected = profiles.isEmpty()? null : profiles.get(0);
        for (JSONObject p:profiles) if (p.optString("id").equals(last)) selected = p;
        select(selected);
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
    @Override protected void onDestroy() { ++version; cancelBrowser();worker.shutdownNow(); super.onDestroy(); }
    @Override public void onBackPressed() { if (history.size()>1) back(); else super.onBackPressed(); }
    private void back() { if (history.size()>1) { history.pop(); refresh(); } }
    private void select(JSONObject p) {
        ++version; active=p; history.clear(); list.removeAllViews();
        getPreferences(0).edit().putString("last",p==null?"":p.optString("id")).apply();
        account.setText(p==null?"＋ 添加账号":display(p)+"  ▾");
        boolean git=p!=null && p.has("sshRepo");
        for(int i=2;i<tools.getChildCount();i++)tools.getChildAt(i).setVisibility(git?View.GONE:View.VISIBLE);
        ((TextView)tools.getChildAt(1)).setText(git?"SSH 分支":"仓库");
        if (wide) detail.setText("");
        if (p!=null) { home(req("repos")); return; }
        status.setText("从这里连接 GitHub");
        list.addView(label("你的代码与协作",25,INK,true));
        list.addView(label("在 GitHub 官网登录或使用访问令牌。也可通过 SSH 私钥和证书查看仓库分支。",16,MUTED,false));
        TextView signIn=button("用 GitHub 账号登录",()->edit(null,true));
        paint(signIn,BLUE);signIn.setTextColor(Color.WHITE);list.addView(signIn);
        list.addView(button("添加 GitHub 账号 · Token、SSH 或代理",()->edit(null)));
    }
    private static final int PICK_SSH=71, SAVE_ZIP=72;
    private Consumer<String> picked;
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
        if(code!=PICK_SSH && code!=SAVE_ZIP) return;
        Consumer<String> receive=picked; picked=null;
        byte[] zip=archive; archive=null;
        if(result!=RESULT_OK || data==null || data.getData()==null) return;
        android.net.Uri uri=data.getData();
        if(!"content".equals(uri.getScheme())) {status.setText("请选择系统文档");return;}
        if(code==SAVE_ZIP && zip!=null) {
            worker.execute(()->{
                try {
                    try(OutputStream out=getContentResolver().openOutputStream(uri,"wt")) {out.write(zip);}
                    runOnUiThread(()->status.setText("已保存加密 ZIP，请妥善保管密码"));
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

    AlertDialog exportZip(List<JSONObject> records, Consumer<byte[]> save) {
        LinearLayout panel=box(false);panel.setPadding(dp(16),0,dp(16),0);
        panel.addView(label("将导出全部 "+records.size()+" 个档案，包含令牌、代理密码、SSH 私钥、口令和证书。请使用独立长密码，仅保存到可信位置。",14,INK,false));
        EditText pass=input(panel,"本次备份密码","",true);
        EditText again=input(panel,"再次输入密码","",true);
        // Single-line Android fields may add an implicit length filter.
        pass.setFilters(new InputFilter[0]);again.setFilters(new InputFilter[0]);
        TextView warning=label("密码不会保存，遗失无法找回。",13,MUTED,false);panel.addView(warning);
        ScrollView frame=new ScrollView(this);frame.addView(panel);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle("导出加密 ZIP").setView(frame)
            .setPositiveButton("选择保存位置",null).setNegativeButton("取消",null).create();
        dialog.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        dialog.show();
        dialog.getButton(-1).setFilterTouchesWhenObscured(true);
        dialog.getButton(-1).setOnClickListener(v->{
            if(pass.getText().toString().trim().isEmpty()) {
                warning.setText("请输入备份密码");return;
            }
            if(!TextUtils.equals(pass.getText(),again.getText())) {
                warning.setText("两次输入的密码不一致");return;
            }
            byte[] pw=pass.getText().toString().getBytes(UTF_8);
            byte[] input=new JSONArray(records).toString().getBytes(UTF_8);
            pass.setText("");again.setText("");dialog.getButton(-1).setEnabled(false);
            warning.setText("正在加密…");
            worker.execute(()->{
                byte[] encrypted;
                try { encrypted=backup(input,pw); }
                finally { Arrays.fill(input,(byte)0); Arrays.fill(pw,(byte)0); }
                runOnUiThread(()->{
                    if(isDestroyed() || !dialog.isShowing())return;
                    dialog.dismiss();
                    if(encrypted==null){status.setText("无法加密备份");return;}
                    save.accept(encrypted);
                });
            });
        });
        return dialog;
    }

    private void saveZip(byte[] encrypted) {
        archive=encrypted;
        try {
            startActivityForResult(new Intent(Intent.ACTION_CREATE_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE).setType("application/zip")
                .putExtra(Intent.EXTRA_TITLE,"MyGitHub-backup.zip"),SAVE_ZIP);
        } catch(android.content.ActivityNotFoundException e) {
            archive=null;status.setText("系统文件选择器不可用");
        }
    }

    private static String display(JSONObject p) { return (p.has("sshRepo")?"":"@")+p.optString("login"); }
    private void choose() {
        if (profiles.isEmpty()) { edit(null); return; }
        ArrayList<String> names = new ArrayList<>();
        for (JSONObject p:profiles) names.add(display(p)+"    ·    "+p.optString("mode"));
        names.add("＋ 添加账号"); names.add("导出全部档案 · 加密 ZIP");
        new AlertDialog.Builder(this).setTitle("选择账号").setItems(names.toArray(new String[0]),(d,i)->{
            if (i==profiles.size()) edit(null); else if(i>profiles.size()) exportZip(profiles,this::saveZip); else select(profiles.get(i));
        }).show();
    }

    private void run(JSONObject profile, JSONObject query, Consumer<JSONObject> done) {
        int generation = ++version;
        worker.execute(()->{
            try {
                String ca = profile.has("sshRepo")?"":Vault.roots(this);
                byte[] bytes = call(profile.toString().getBytes(UTF_8),query.toString().getBytes(UTF_8),ca.getBytes(UTF_8));
                JSONObject result = new JSONObject(new String(bytes,UTF_8));
                runOnUiThread(()-> { if (version==generation && !isFinishing()) done.accept(result); });
            } catch(Exception e) {
                runOnUiThread(()-> { if(version==generation) done.accept(json("error","系统证书或响应读取失败")); });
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
    private void authorize() { authorize(""); }
    private void authorize(String sharedLink) {
        if(profiles.isEmpty()){choose();return;}
        ArrayList<JSONObject> web=new ArrayList<>();
        for(JSONObject p:profiles) if(!p.has("sshRepo")) web.add(p);
        if(web.isEmpty()){status.setText("请先添加 GitHub 网页或令牌账号");return;}
        String[] names=new String[web.size()];
        for(int i=0;i<web.size();i++)names[i]=display(web.get(i));
        new AlertDialog.Builder(this).setTitle("用哪个账号授权其他应用？").setItems(names,(dialog,index)->{
            JSONObject p=web.get(index);
            LinearLayout form=box(false);form.setPadding(dp(16),0,dp(16),0);
            form.addView(label("请在 GitHub 页面核对 "+names[index]+"、应用名和权限。浏览器使用自己的登录状态与网络。",15,INK,false));
            form.addView(label("网页 OAuth 请粘贴原始授权链接。使用设备码时留空，在官网输入你本人刚发起的设备码。",14,MUTED,false));
            EditText link=input(form,"https://github.com/login/oauth/authorize?…",sharedLink,false);
            TextView hint=label("",13,MUTED,false);form.addView(hint);
            AlertDialog d=new AlertDialog.Builder(this).setTitle("授权其他应用").setView(form)
                .setPositiveButton("前往 GitHub",null).setNegativeButton("取消",null).show();
            d.getButton(-1).setOnClickListener(v->{
                String raw=link.getText().toString().trim();
                run(json("login",p.optString("login")),json("op","authorize","link",raw),r->{
                    if(!d.isShowing())return;
                    if(!r.optBoolean("ok")){hint.setText(r.optString("error"));return;}
                    d.dismiss();browser(r.optString("url"));
                });
            });
        }).show();
    }
    private void webLogin(JSONObject route,boolean full,Consumer<String> receive) {
        JSONObject flow=localLogin(json("op","browserStart","privateRepos",full));
        if(!flow.optBoolean("ok")) {
            Toast.makeText(this,flow.optString("error"),Toast.LENGTH_LONG).show();return;
        }
        browserSession=flow.optString("session");
        String session=browserSession;
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle("等待 GitHub 授权")
            .setMessage("请在 github.com 核对账号和权限。完成后会自动验证并保存账号。\n\n授权服务  "+loginConfig.optString("origin"))
            .setPositiveButton("重新打开网页",null).setNegativeButton("取消",null).show();
        Runnable launch=()->browser(flow.optString("url"));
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

    private void oauth(JSONObject route,boolean expanded,boolean auto,Consumer<String> receive) {
        LinearLayout panel=box(false);panel.setPadding(dp(18),0,dp(18),0);
        String preset=loginConfig.optString("client");
        String configured=getPreferences(0).getString("client",preset);
        panel.addView(label(configured.isEmpty()?"此版本尚未绑定应用。首次设置需填写启用 Device Flow 的公开 Client ID。不要输入 GitHub 密码或 Client Secret。":"在 GitHub 官网输入设备码并核对账号。密码和二次验证只在官网填写。",14,MUTED,false));
        EditText client=input(panel,"OAuth Client ID",configured,false);
        if(configured.isEmpty())panel.addView(button("在 GitHub 注册 OAuth App",()->browser("https://github.com/settings/applications/new")));
        CheckBox full=new CheckBox(this);full.setText("额外授予 repo 读写和 notifications 权限");
        full.setChecked(expanded);panel.addView(full);
        TextView code=label("",24,BLUE,true);code.setTextIsSelectable(true);panel.addView(code);
        TextView info=label("默认仅申请 read:user。请在官网确认应用名称。",14,INK,false);panel.addView(info);
        ScrollView frame=new ScrollView(this);frame.addView(panel);
        AlertDialog d=new AlertDialog.Builder(this).setTitle(configured.isEmpty()?"首次设置 GitHub 登录":"设备码登录").setView(frame)
            .setPositiveButton("获取设备码",null).setNegativeButton("取消",null).show();
        class Device implements Runnable {
            String id,device;long end;int delay;
            void error(String message) {
                code.setText("");info.setText(message);client.setEnabled(true);full.setEnabled(true);
                d.getButton(-1).setText("重新获取");d.getButton(-1).setEnabled(true);device=null;
            }
            void start() {
                if(device!=null){browser("https://github.com/login/device");return;}
                id=client.getText().toString().trim();
                client.setEnabled(false);full.setEnabled(false);d.getButton(-1).setEnabled(false);
                info.setText("正在请求设备码…");
                runRequest(json("op","deviceStart","client",id,"privateRepos",full.isChecked()),r->{
                    device=r.optString("device");delay=r.optInt("interval");end=android.os.SystemClock.elapsedRealtime()+r.optLong("expires")*1000;
                    getPreferences(0).edit().putString("client",id).apply();
                    code.setText(r.optString("code"));
                    info.setText("记住上方代码，在 GitHub 输入后返回。请勿转发。");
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
        d.getButton(-1).setOnClickListener(v->device.start());
        d.setOnDismissListener(v->code.removeCallbacks(device));
        if(auto && !configured.isEmpty())device.start();
    }
    private void edit(JSONObject old) {edit(old,false);}
    private void edit(JSONObject old,boolean quickLogin) {
        boolean adding = old==null;
        JSONObject p = adding ? new JSONObject() : old;
        LinearLayout fields = box(false); fields.setPadding(dp(20),0,dp(20),0);
        LinearLayout web=box(false);fields.addView(web);
        TextView oauthButton=button("用 GitHub 账号登录",()->{});
        paint(oauthButton,BLUE);oauthButton.setTextColor(Color.WHITE);web.addView(oauthButton);
        boolean webEnabled=!loginConfig.optString("origin").isEmpty();
        CheckBox extra=new CheckBox(this);extra.setText("另授予仓库读写和通知权限");web.addView(extra);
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
        if(!adding) ssh.setVisibility(View.GONE);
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
        TextView info=label("保存前会验证 GitHub 身份",13,MUTED,false); fields.addView(info);
        ScrollView frame=new ScrollView(this); frame.addView(fields);
        AlertDialog d=new AlertDialog.Builder(this).setTitle(adding?"添加账号":display(p))
            .setView(frame).setPositiveButton("保存",null).setNegativeButton("取消",null)
            .setNeutralButton("测试连接",null).create();
        if(!adding) fields.addView(button("移除本机账号",()->new AlertDialog.Builder(this)
            .setMessage("从本机移除 "+display(p)+"？").setNegativeButton("取消",null)
            .setPositiveButton("移除",(x,i)->{
                if(!vault.remove(p.optString("id"))) { info.setText("无法删除"); return; }
                profiles.remove(p); d.dismiss(); select(profiles.isEmpty()?null:profiles.get(0));
            }).show()));
        d.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        d.show();
        d.setOnDismissListener(x->picked=null);
        View[] controls={ssh,repo,key,cert,clear,phrase,oauthButton,deviceButton,extra,token,mode,host,port,user,pass};
        for(int which:new int[]{-1,-3,0,1}) (which==0?oauthButton:which==1?deviceButton:d.getButton(which)).setOnClickListener(v->{
            int pos=mode.getSelectedItemPosition(), number=0;
            if(pos!=0) try {number=Integer.parseInt(port.getText().toString());}
            catch(NumberFormatException e){info.setText("请输入代理端口");return;}
            JSONObject candidate=json("token",token.getText().toString().trim(),"mode",modes[pos],"port",number,
                "host",pos==0?"":host.getText().toString().trim(),"user",pos==0?"":user.getText().toString(),
                "password",pos==0?"":pass.getText().toString(),"id",p.optString("id"));
            if(ssh.isChecked()) {
                candidate.remove("token");
                try {
                    candidate.put("sshRepo",repo.getText().toString().trim()).put("sshKey",files[0])
                        .put("sshCert",files[1]).put("sshPass",phrase.getText().toString());
                } catch(JSONException e) {info.setText("档案格式错误");return;}
            }
            if(which>=0) {
                candidate.remove("token");
                Consumer<String> receive=value->{
                    if(!d.isShowing() || isDestroyed())return;
                    token.setText(value);d.getButton(-1).performClick();
                };
                if(which==0 && webEnabled)webLogin(candidate,extra.isChecked(),receive);
                else oauth(candidate,extra.isChecked(),which==0,receive);
                return;
            }
            for(View field:controls) field.setEnabled(false);
            info.setText("正在验证连接…");
            d.getButton(-1).setEnabled(false); d.getButton(-3).setEnabled(false);
            run(candidate,req("check"),r->{
                if(!d.isShowing()) return;
                for(View field:controls) field.setEnabled(true);
                d.getButton(-1).setEnabled(true); d.getButton(-3).setEnabled(true);
                if(!r.optBoolean("ok")){info.setText(r.optString("error"));return;}
                info.setText((ssh.isChecked()?"":"@")+r.optString("login")+"  ·  已连接  "+r.optLong("ms")+" ms");
                if(which==-3) return;
                try {
                    candidate.put("id",r.getString("id")); candidate.put("login",r.getString("login"));
                    for(JSONObject other:profiles) if(other!=old && other.optString("id").equals(r.optString("id"))) {
                        info.setText("此账号已存在，请切换到该账号编辑");return;
                    }
                    vault.save(candidate);
                    profiles.remove(old); profiles.add(candidate); d.dismiss(); select(candidate);
                } catch(Exception e) {info.setText("无法安全保存账号");}
            });
        });
        if(quickLogin)oauthButton.performClick();
    }
    private void compose(JSONObject next) {
        LinearLayout panel=box(false);panel.setPadding(dp(18),dp(10),dp(18),dp(10));
        String who="@"+active.optString("login")+"  →  "+next.optString("repo");
        panel.addView(label(who,15,BLUE,true));
        EditText title=input(panel,"标题","",false);
        EditText body=new EditText(this);body.setHint("问题描述");body.setMinLines(4);body.setGravity(Gravity.TOP);
        body.setSaveEnabled(false);panel.addView(body);
        TextView result=label("",13,MUTED,false);panel.addView(result);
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
                        editor.dismiss();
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
    private void home(JSONObject q){ if(active==null){choose();return;} history.clear(); history.push(q); refresh(); }
    private void showPreview(String text,boolean code){
        if (wide) {
            detail.setTypeface(code?Typeface.MONOSPACE:Typeface.DEFAULT); detail.setText(text); preview.scrollTo(0,0);
        } else {
            TextView t=label(text,14,INK,false); t.setTextIsSelectable(true);
            if(code) t.setTypeface(Typeface.MONOSPACE);
            list.addView(t); scroll.scrollTo(0,0);
        }
    }
    private void refresh() {
        if (active==null || history.isEmpty()) return;
        JSONObject q=history.peek();
        status.setText("正在加载…");
        if (!wide || !q.has("path")) list.removeAllViews();
        if (wide) detail.setText("选择条目查看详情");
        run(active,q,r->{
            if(!r.optBoolean("ok")) {status.setText(r.optString("error")); return;}
            String where=active.has("sshRepo")?"SSH · 分支":q.optString("path",q.optString("repo",q.optString("op")));
            status.setText(where+"  ·  "+r.optLong("ms")+" ms"+(r.has("text")?"  ·  Git 校验通过":""));
            if(r.has("text")) {showPreview(r.optString("text"),true);return;}
            list.removeAllViews(); scroll.scrollTo(0,0);
            JSONArray items=r.optJSONArray("rows");
            if(items.length()==0) list.addView(label("暂无内容",16,MUTED,false));
            for(int i=0;i<items.length();i++){
                JSONObject item=items.optJSONObject(i);
                LinearLayout card=box(false); paint(card, Color.WHITE);
                TextView title=label(item.optString("title"),16,INK,true);title.setMaxLines(2);
                TextView sub=label(item.optString("detail"),13,MUTED,false);sub.setMaxLines(2);
                card.addView(title);card.addView(sub); card.setFocusable(true);
                card.setOnClickListener(v->{
                    JSONObject next=item.optJSONObject("next");
                    if(next!=null && "compose".equals(next.optString("op"))) {compose(next);return;}
                    if (next!=null){
                        if(wide && q!=history.peek() && history.size()>1) history.pop();
                        history.push(next);refresh();
                    } else {
                        String text=item.optString("title")+"\n\n"+item.optString("detail");
                        if(wide) showPreview(text,false);
                        else {
                            ScrollView panel=new ScrollView(this); TextView t=label(text,15,INK,false);
                            t.setTextIsSelectable(true);panel.addView(t);
                            new AlertDialog.Builder(this).setView(panel).setPositiveButton("关闭",null).show();
                        }
                    }
                });
                LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);lp.setMargins(dp(5),0,dp(5),dp(8));
                list.addView(card,lp);
            }
        });
    }
}
