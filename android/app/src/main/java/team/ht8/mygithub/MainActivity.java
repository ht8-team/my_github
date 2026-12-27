package team.ht8.mygithub;

import android.app.*;
import android.os.Bundle;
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
    static native byte[] call(byte[] profile, byte[] request, byte[] roots);
    private static final int INK=0xff17273b, MUTED=0xff526981, BLUE=0xff1055b7, BG=0xfff3f6fb;
    private final ExecutorService worker = Executors.newFixedThreadPool(3);
    private final ArrayDeque<JSONObject> history = new ArrayDeque<>();
    private final ArrayList<JSONObject> profiles = new ArrayList<>();
    private Vault vault;
    private JSONObject active;
    private int version;
    private TextView account, status, detail;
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
        LinearLayout tools = box(true);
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
        if(saved==null && selected!=null && android.content.Intent.ACTION_SEND.equals(getIntent().getAction())) {
            String link=getIntent().getStringExtra(android.content.Intent.EXTRA_TEXT);
            if(link!=null && link.length()<=8192 && link.startsWith("https://github.com/login/oauth/authorize?"))
                authorize(link.trim());
            else Toast.makeText(this,"仅支持 GitHub OAuth 授权链接",Toast.LENGTH_LONG).show();
        }
    }

    @Override protected void onSaveInstanceState(Bundle out) {
        if (active != null) out.putString("id",active.optString("id"));
        super.onSaveInstanceState(out);
    }
    @Override protected void onDestroy() { ++version; worker.shutdownNow(); super.onDestroy(); }
    @Override public void onBackPressed() { if (history.size()>1) back(); else super.onBackPressed(); }
    private void back() { if (history.size()>1) { history.pop(); refresh(); } }
    private void select(JSONObject p) {
        ++version; active=p; history.clear(); list.removeAllViews();
        getPreferences(0).edit().putString("last",p==null?"":p.optString("id")).apply();
        account.setText(p==null?"＋ 添加账号":"@"+p.optString("login")+"  ▾");
        if (wide) detail.setText("");
        if (p!=null) { home(req("repos")); return; }
        status.setText("从这里连接 GitHub");
        list.addView(label("你的代码与协作",25,INK,true));
        list.addView(label("通过 OAuth 或访问令牌登录，查看仓库、提交和待处理的请求。凭据仅保存在本机。",16,MUTED,false));
        TextView add=button("＋  添加 GitHub 账号",()->edit(null));
        paint(add,BLUE); add.setTextColor(Color.WHITE); list.addView(add);
    }
    private void choose() {
        if (profiles.isEmpty()) { edit(null); return; }
        ArrayList<String> names = new ArrayList<>();
        for (JSONObject p:profiles) names.add("@"+p.optString("login")+"    ·    "+p.optString("mode"));
        names.add("＋ 添加账号");
        new AlertDialog.Builder(this).setTitle("选择账号").setItems(names.toArray(new String[0]),(d,i)->{
            if (i==profiles.size()) edit(null); else select(profiles.get(i));
        }).show();
    }

    private void run(JSONObject profile, JSONObject query, Consumer<JSONObject> done) {
        int generation = ++version;
        worker.execute(()->{
            try {
                String ca = Vault.roots(this);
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
        String[] names=new String[profiles.size()];
        for(int i=0;i<profiles.size();i++)names[i]="@"+profiles.get(i).optString("login");
        new AlertDialog.Builder(this).setTitle("用哪个账号授权其他应用？").setItems(names,(dialog,index)->{
            JSONObject p=profiles.get(index);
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
    private void oauth(JSONObject route,Consumer<String> receive) {
        LinearLayout panel=box(false);panel.setPadding(dp(18),0,dp(18),0);
        panel.addView(label("仅使用自己注册或信任的 OAuth App，需启用 Device Flow。不要输入 Client Secret。",14,MUTED,false));
        EditText client=input(panel,"OAuth Client ID",getPreferences(0).getString("client",""),false);
        CheckBox full=new CheckBox(this);full.setText("额外授予 repo 读写和 notifications 权限");
        panel.addView(full);
        TextView code=label("",24,BLUE,true);code.setTextIsSelectable(true);panel.addView(code);
        TextView info=label("默认仅申请 read:user。请在官网确认应用名称。",14,INK,false);panel.addView(info);
        ScrollView frame=new ScrollView(this);frame.addView(panel);
        AlertDialog d=new AlertDialog.Builder(this).setTitle("GitHub OAuth 登录").setView(frame)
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
    }
    private void edit(JSONObject old) {
        boolean adding = old==null;
        JSONObject p = adding ? new JSONObject() : old;
        LinearLayout fields = box(false); fields.setPadding(dp(20),0,dp(20),0);
        TextView oauthButton=button("使用 GitHub OAuth 登录",()->{});
        paint(oauthButton,BLUE);oauthButton.setTextColor(Color.WHITE);fields.addView(oauthButton);
        fields.addView(label("也可使用 GitHub PAT。可先配置下方代理。",13,MUTED,false));
        EditText token = input(fields,"访问令牌",p.optString("token"),true);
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
        AlertDialog d=new AlertDialog.Builder(this).setTitle(adding?"添加账号":"@"+p.optString("login"))
            .setView(frame).setPositiveButton("保存",null).setNegativeButton("取消",null)
            .setNeutralButton("测试连接",null).create();
        if(!adding) fields.addView(button("移除本机账号",()->new AlertDialog.Builder(this)
            .setMessage("从本机移除 @"+p.optString("login")+"？").setNegativeButton("取消",null)
            .setPositiveButton("移除",(x,i)->{
                if(!vault.remove(p.optString("id"))) { info.setText("无法删除"); return; }
                profiles.remove(p); d.dismiss(); select(profiles.isEmpty()?null:profiles.get(0));
            }).show()));
        d.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        d.show();
        for(int which:new int[]{-1,-3,0}) (which==0?oauthButton:d.getButton(which)).setOnClickListener(v->{
            int pos=mode.getSelectedItemPosition(), number=0;
            if(pos!=0) try {number=Integer.parseInt(port.getText().toString());}
            catch(NumberFormatException e){info.setText("请输入代理端口");return;}
            JSONObject candidate=json("token",token.getText().toString().trim(),"mode",modes[pos],"port",number,
                "host",pos==0?"":host.getText().toString().trim(),"user",pos==0?"":user.getText().toString(),
                "password",pos==0?"":pass.getText().toString(),"id",p.optString("id"));
            if(which==0) {
                candidate.remove("token");
                oauth(candidate,value->{token.setText(value);d.getButton(-1).performClick();});return;
            }
            for(View field:new View[]{oauthButton,token,mode,host,port,user,pass}) field.setEnabled(false);
            info.setText("正在验证连接…");
            d.getButton(-1).setEnabled(false); d.getButton(-3).setEnabled(false);
            run(candidate,req("check"),r->{
                if(!d.isShowing()) return;
                for(View field:new View[]{oauthButton,token,mode,host,port,user,pass}) field.setEnabled(true);
                d.getButton(-1).setEnabled(true); d.getButton(-3).setEnabled(true);
                if(!r.optBoolean("ok")){info.setText(r.optString("error"));return;}
                info.setText("@"+r.optString("login")+"  ·  已连接  "+r.optLong("ms")+" ms");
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
            String where=q.optString("path",q.optString("repo",q.optString("op")));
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
