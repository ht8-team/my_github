package team.ht8.mygithub;

import android.app.*;
import android.content.*;
import android.os.Bundle;
import android.view.*;
import android.view.inspector.WindowInspector;
import android.widget.*;
import org.json.JSONObject;
import static java.nio.charset.StandardCharsets.UTF_8;

// Runs only in a disposable Actions emulator. Never supply a live GitHub token.
public final class DeviceChecks extends Instrumentation {
    private String shape;
    @Override public void onCreate(Bundle args) { shape = args.getString("shape"); start(); }

    private void check(boolean condition, String msg) {
        if(!condition) throw new AssertionError(msg);
    }
    private View find(View v,String name) {
        if(v instanceof TextView && ((TextView)v).getText().toString().contains(name)) return v;
        if(v instanceof ViewGroup) {
            ViewGroup parent=(ViewGroup)v;
            for(int i=0;i<parent.getChildCount();i++) {
                View result=find(parent.getChildAt(i), name);
                if(result!=null) return result;
            }
        }
        return null;
    }
    // The Actions emulator runs API 34. Inspect only the app's own dialog
    // windows, independent of IME focus and accessibility service timing.
    private void control(String label,boolean click) {
        waitForIdleSync();
        boolean[] passed={false};
        runOnMainSync(()->{
            for(View window:WindowInspector.getGlobalWindowViews()) {
                View view=find(window,label);
                if(view==null || !view.isShown()) continue;
                if(!view.isEnabled() || !view.isClickable()) return;
                if(click) {
                    if(!(view instanceof CheckBox))return;
                    CheckBox mode=(CheckBox)view;
                    boolean before=mode.isChecked();
                    mode.performClick();
                    passed[0]=mode.isChecked()!=before;
                } else passed[0]=true;
                return;
            }
        });
        check(passed[0],"Missing or inactive dialog control: "+label);
    }
    private void switchProfile(View root,String name,boolean fromProfile) {
        runOnMainSync(()->{
            if(fromProfile) {
                TextView profile=root.findViewWithTag("profile-tab");
                check(profile.getCompoundDrawablesRelative()[1]!=null && profile.performLongClick(),"profile shortcut");
            } else find(root,"@fixture-").performClick();
        });
        waitForIdleSync();
        boolean[] clicked={false};
        runOnMainSync(()->{
            for(View window:WindowInspector.getGlobalWindowViews()) {
                View item=find(window,name);
                if(item==null || !item.isShown())continue;
                ViewParent parent=item.getParent();
                while(parent!=null && !(parent instanceof ListView))parent=parent.getParent();
                if(parent==null)continue;
                ListView list=(ListView)parent;
                int index=list.getPositionForView(item);
                if(index<0)continue;
                clicked[0]=list.performItemClick(item,index,list.getItemIdAtPosition(index));
                return;
            }
        });
        waitForIdleSync();
        check(clicked[0] && find(root,name)!=null,"account picker");
    }
    // Only render the synthetic dashboard in this disposable emulator.
    // The app's window capture policy stays enabled for all builds.
    private void checkHome(Activity screen) {
        waitForIdleSync();
        runOnMainSync(()->{
            View root=screen.findViewById(android.R.id.content);
            View add=root.findViewWithTag("toolbar:新建 Issue");
            View search=root.findViewWithTag("toolbar:搜索仓库");
            check(add!=null && add.isShown() && search!=null && search.isShown(),"home actions");
            TextView issues=(TextView)find(root,"Issues");
            check(issues.isClickable() && issues.getCompoundDrawablesRelative()[0]!=null,"work row");
            check((screen.getWindow().getAttributes().flags&WindowManager.LayoutParams.FLAG_SECURE)!=0,"private window");
            android.graphics.Bitmap image=android.graphics.Bitmap.createBitmap(root.getWidth(),root.getHeight(),
                android.graphics.Bitmap.Config.ARGB_8888);
            root.draw(new android.graphics.Canvas(image));
            try(java.io.FileOutputStream out=screen.openFileOutput("home-"+shape+".png",Context.MODE_PRIVATE)) {
                check(image.compress(android.graphics.Bitmap.CompressFormat.PNG,100,out),"render home");
            } catch(java.io.IOException e) {throw new AssertionError(e);}
            finally {image.recycle();}
            add.performClick();
        });
        waitForIdleSync();
        runOnMainSync(()->{
            for(View window:WindowInspector.getGlobalWindowViews()) {
                if(find(window,"新建 Issue · @fixture-")==null)continue;
                AutoCompleteTextView input=findInput(window);
                check(input!=null,"repository input");
                input.setText("not-a-repository");
                window.findViewById(android.R.id.button1).performClick();
                check(input.getError()!=null,"repository validation");
                input.setText("octo-lab/desktop",false);
                window.findViewById(android.R.id.button1).performClick();
                return;
            }
            throw new AssertionError("new issue dialog");
        });
        waitForIdleSync();
        runOnMainSync(()->{
            for(View window:WindowInspector.getGlobalWindowViews()) {
                if(find(window,"发布 Issue")==null)continue;
                String user=find(screen.getWindow().getDecorView(),"@fixture-one")!=null?"@fixture-one":"@fixture-two";
                check(find(window,user+"  →  octo-lab/desktop")!=null,"issue author and target");
                window.findViewById(android.R.id.button2).performClick();
                return;
            }
            throw new AssertionError("issue editor");
        });
        waitForIdleSync();
    }
    private AutoCompleteTextView findInput(View view) {
        if(view instanceof AutoCompleteTextView field)return field;
        if(view instanceof ViewGroup group)for(int i=0;i<group.getChildCount();++i) {
            AutoCompleteTextView match=findInput(group.getChildAt(i));
            if(match!=null)return match;
        }
        return null;
    }
    private void checkDirectory(Activity host) throws Exception {
        org.json.JSONArray entries=new org.json.JSONArray();
        for(int i=0;i<1000;i++)entries.put(new JSONObject().put("title","test-"+i+".java")
            .put("detail","128 B").put("next",new JSONObject().put("path","test-"+i+".java")));
        JSONObject state=new JSONObject();
        java.util.concurrent.atomic.AtomicReference<JSONObject> opened=new java.util.concurrent.atomic.AtomicReference<>();
        FilePane[] pane=new FilePane[1];
        Dialog[] dialog=new Dialog[1];
        runOnMainSync(()->{
            pane[0]=new FilePane(host);
            dialog[0]=new Dialog(host);
            dialog[0].setContentView(pane[0]);
            pane[0].show(state,entries,opened::set);
            dialog[0].show();
            dialog[0].getWindow().setLayout(-1,-1);
        });
        waitForIdleSync();
        ListView list=(ListView)pane[0].getChildAt(2);
        EditText filter=(EditText)pane[0].getChildAt(0);
        check(list.getCount()==1000 && list.getChildCount()>0 && list.getChildCount()<100,"recycled file list");
        runOnMainSync(()->list.setSelectionFromTop(500,0));waitForIdleSync();
        runOnMainSync(()->{pane[0].clear();pane[0].show(state,entries,opened::set);});
        waitForIdleSync();
        check(list.getFirstVisiblePosition()==500,"restore directory position");
        runOnMainSync(()->filter.setText("999.JAVA"));waitForIdleSync();
        check(list.getCount()==1,"local file search");
        runOnMainSync(()->{
            list.performItemClick(list.getChildAt(0),0,0);
            pane[0].clear();pane[0].show(state,entries,opened::set);
        });
        waitForIdleSync();
        check(list.getCount()==1 && "test-999.java".equals(opened.get().getString("path")),"filtered target");
        runOnMainSync(dialog[0]::dismiss);waitForIdleSync();
    }
    private Activity recreate(Activity current,Runnable action) throws Exception {
        java.util.concurrent.BlockingQueue<Activity> resumed=new java.util.concurrent.LinkedBlockingQueue<>();
        Application.ActivityLifecycleCallbacks callbacks=new Application.ActivityLifecycleCallbacks() {
            public void onActivityCreated(Activity a,Bundle state){}
            public void onActivityStarted(Activity a){}
            public void onActivityResumed(Activity a){if(a instanceof MainActivity && a!=current)resumed.add(a);}
            public void onActivityPaused(Activity a){}
            public void onActivityStopped(Activity a){}
            public void onActivitySaveInstanceState(Activity a,Bundle state){}
            public void onActivityDestroyed(Activity a){}
        };
        current.getApplication().registerActivityLifecycleCallbacks(callbacks);
        try {
            runOnMainSync(action);
            Activity next=resumed.poll(15,java.util.concurrent.TimeUnit.SECONDS);
            check(next!=null,"activity recreation");
            waitForIdleSync();
            return next;
        } finally {current.getApplication().unregisterActivityLifecycleCallbacks(callbacks);}
    }
    private void windowsMigration(Context target) throws Exception {
        byte[] zip;
        try(java.io.FileInputStream input=target.openFileInput("windows-sample.zip")) {
            zip=input.readAllBytes();
        }
        check(MainActivity.restore(zip,"wrong".getBytes(UTF_8))==null,"reject wrong migration password");
        byte[] decoded=MainActivity.restore(zip,"示例-移行-7".getBytes(UTF_8));
        check(decoded!=null,"Windows ZIP on Android");
        org.json.JSONArray items=new org.json.JSONArray(new String(decoded,UTF_8));
        java.util.Arrays.fill(decoded,(byte)0);
        Vault vault=new Vault(target);
        check(items.length()==2 && vault.load().isEmpty(),"initial migration state");
        for(int i=0;i<2;i++)vault.save(items.getJSONObject(i));
        java.util.Map<String,JSONObject> reloaded=new java.util.HashMap<>();
        for(JSONObject item:new Vault(target).load())reloaded.put(item.getString("id"),item);
        JSONObject primary=reloaded.get("701"),other=reloaded.get("702");
        check(primary!=null && other!=null && "synthetic-only".equals(primary.getString("token")) &&
            "研发".equals(primary.getString("group")) && "桌面 → 手机".equals(primary.getString("note")) &&
            primary.getInt("port")==1080 && "socks5".equals(primary.getString("mode")) &&
            "other-fixture".equals(other.getString("token")) && other.getInt("port")==8080 &&
            "http".equals(other.getString("mode")),"separate credentials and routes after migration");
        check(vault.remove("701") && vault.remove("702") && vault.load().isEmpty(),"migration cleanup");
    }
    @Override public void onStart() {
        Bundle output=new Bundle();
        try {
            Context target=getTargetContext();
            windowsMigration(target);
            Activity screen=startActivitySync(new Intent(target,MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
            waitForIdleSync();
            check(screen.getResources().getConfiguration().screenWidthDp>=720 == "tablet".equals(shape),"width");
            int night=screen.getResources().getConfiguration().uiMode & android.content.res.Configuration.UI_MODE_NIGHT_MASK;
            check((night==android.content.res.Configuration.UI_MODE_NIGHT_YES)=="tablet".equals(shape),"night mode");
            JSONObject metadata=new JSONObject().put("login","example").put("note","Work phone").put("group","开发");
            check(AccountPicker.matches(metadata,"PHONE","开发") && !AccountPicker.matches(metadata,"example","其他"),"group and note filters");
            Workspace local=new Workspace();
            JSONObject a=new JSONObject().put("id","11"),b=new JSONObject().put("id","12");
            local.forProfile(a).drafts.put("key","draft");
            check(local.forProfile(b).drafts.isEmpty(),"draft isolation");
            local.forget(a);check(local.forProfile(a).drafts.isEmpty(),"forget drafts");
            JSONObject folder=new JSONObject().put("op","files").put("repo","a/b").put("ref","main");
            JSONObject file=new JSONObject(folder.toString()).put("path","file");
            check(Workspace.sameDirectory(folder,file) && !Workspace.sameDirectory(folder,file.put("ref","other")),"tablet directory identity");
            View root=screen.getWindow().getDecorView();
            check(find(root,"恢复加密 ZIP")!=null,"restore entry");
            check(find(root,"WebDAV 同步")!=null,"WebDAV entry");
            check(find(root,"v"+target.getPackageManager().getPackageInfo(target.getPackageName(),0).versionName)!=null,"visible version");
            byte[] rejected=MainActivity.dav(new JSONObject().put("url","http://localhost/file.zip")
                .toString().getBytes(UTF_8),"x".getBytes(UTF_8),null,new byte[0]);
            check(new JSONObject(new String(rejected,UTF_8)).has("error"),"reject HTTP WebDAV before connecting");
            check(Preview.format("# Title\n- **item**","md",0).toString().equals("Title\n• item"),"markdown");
            check(Preview.format("+++\n-old\n+new","diff",0).toString().equals("+++\n-old\n+new"),"diff");
            View add=find(root,"添加 GitHub 账号");
            check(add!=null && add.isShown(),"add account");
            if("tablet".equals(shape)) check(add.getWidth()<root.getWidth()/2,"two columns");
            else check(add.getWidth()>root.getWidth()/2,"single column");
            org.json.JSONArray parts=new org.json.JSONArray("[[17,\"标题\"],[4,\"👋\"]]");
            check(Preview.runs(parts,0).toString().equals("标题👋"),"Markdown fragments");
            runOnMainSync(()->{
                SourceView view=new SourceView(screen,0,0);
                view.display("a\n👋\na",true);
                check(view.locate("a",false)==0 && view.locate("a",false)==5 &&
                    view.locate("a",false)==0,"next and wrap");
                check(view.locate("3",true)==5 && view.locate("4",true)==-1 &&
                    view.getText().toString().equals("a\n👋\na"),"source offsets and gutter");
            });
            JSONObject edit=new JSONObject().put("repo","a/b").put("action","editFile").put("path","src/a.txt")
                .put("ref","main").put("input","文件内容").put("sha","fixture");
            check(!Workspace.draftKey(edit,"body").equals(Workspace.draftKey(new JSONObject(edit.toString()).put("ref","other"),"body")),"branch-specific drafts");
            JSONObject line=new JSONObject().put("action","inline").put("line",3);
            check(!Workspace.draftKey(line,"body").equals(Workspace.draftKey(new JSONObject(line.toString()).put("line",4),"body")),"line-specific drafts");
            runOnMainSync(()->{
                java.util.Map<String,String> drafts=new java.util.HashMap<>();
                OperationForm form=new OperationForm(screen,edit,"old\r\n",drafts);
                check(((EditText)form.getChildAt(1)).getText().toString().equals("old\n"),"file editor initial content");
                ((EditText)form.getChildAt(0)).setText("test");
                ((EditText)form.getChildAt(1)).setText("  行\n");
                OperationForm restoredForm=new OperationForm(screen,edit,"old\r\n",drafts);
                JSONObject q=restoredForm.request("101");
                check(q.optString("body").equals("  行\n") && q.optString("confirmedId").equals("101") &&
                    q.optString("sha").equals("fixture"),"file draft whitespace and identity");
                restoredForm.clear();check(drafts.isEmpty(),"clear submitted draft");
            });
            checkDirectory(screen);
            ClipData clip=MainActivity.deviceClip("DEMO-CODE");
            check("DEMO-CODE".contentEquals(clip.getItemAt(0).getText()) &&
                clip.getDescription().getExtras().getBoolean(ClipDescription.EXTRA_IS_SENSITIVE),"private device code");
            JSONObject imported=new JSONObject().put("login","alice").put("id","12").put("mode","socks5")
                .put("host","proxy.example.invalid").put("port",1080);
            check(MainActivity.sameIdentity(imported,new JSONObject().put("id","12")) &&
                !MainActivity.sameIdentity(imported,new JSONObject().put("id","13")),"restore identity");
            runOnMainSync(()->((MainActivity)screen).reviewImport(imported));
            waitForIdleSync();
            control("验证并登录",false);
            runOnMainSync(()->{
                for(View window:WindowInspector.getGlobalWindowViews()) {
                    if(find(window,"proxy.example.invalid:1080")==null)continue;
                    window.findViewById(android.R.id.button2).performClick();return;
                }
                throw new AssertionError("missing backup network");
            });
            waitForIdleSync();
            check(BackupChecks.exercise(this,(MainActivity)screen)==5,"export dialog");
            LoginChecks.exercise(this,(MainActivity)screen);
            runOnMainSync(()->add.performClick());
            waitForIdleSync();
            check(!screen.hasWindowFocus(),"account editor");
            control("用 GitHub 账号登录",false);
            control("通过 SSH 访问 Git 仓库",true);
            control("选择 SSH 私钥",false);
            control("选择 SSH 证书（可选）",false);
            control("通过 SSH 访问 Git 仓库",true);
            control("用 GitHub 账号登录",false);
            byte[] invalid=MainActivity.call("{}".getBytes(UTF_8),"{\"op\":\"check\"}".getBytes(UTF_8),
                Vault.roots(target).getBytes(UTF_8));
            JSONObject reply=new JSONObject(new String(invalid,UTF_8));
            check(!reply.getBoolean("ok") && reply.getString("error").contains("令牌"),"JNI validation");
            Vault vault=new Vault(target);
            Vault routes=new Vault(target,true);
            routes.save(new JSONObject().put("id","123").put("mode","http").put("name","demo"));
            check(vault.load().isEmpty() && routes.load().size()==1 && routes.remove("123"),"separate proxy library");
            JSONObject fake=new JSONObject().put("id","123").put("token","fixture-only");
            fake.put("sshKey","fixture-key").put("sshCert","fixture-certificate").put("sshPass","fixture-pass");
            byte[] payload=("["+fake+"]").getBytes(UTF_8);
            byte[] zip=MainActivity.backup(payload,"fixture-only-备份".getBytes(UTF_8));
            check(zip!=null && zip.length>32 && zip[0]=='P' && zip[1]=='K',"JNI encrypted ZIP");
            check(!new String(zip,UTF_8).contains("fixture-"),"no clear credentials");
            check(MainActivity.backup(payload,new byte[0])==null,"reject empty password");
            JSONObject ssh=new JSONObject().put("sshKey","invalid").put("sshRepo","example/sample");
            byte[] response=MainActivity.call(ssh.toString().getBytes(UTF_8),"{\"op\":\"check\"}".getBytes(UTF_8),new byte[0]);
            check(new JSONObject(new String(response,UTF_8)).getString("error").contains("私钥"),"SSH preflight");
            vault.save(fake);
            check(vault.load().get(0).getString("token").equals("fixture-only"),"keystore roundtrip");
            android.content.SharedPreferences store=target.getSharedPreferences("profiles",Context.MODE_PRIVATE);
            check(store.edit().putString("999","damaged").commit(),"fixture corruption");
            check(vault.load().size()==1 && vault.failedCount()==1,"skip damaged record");
            vault.save(new JSONObject().put("id","999").put("login","recovered"));
            check(vault.load().size()==2 && vault.failedCount()==0,"restore without losing valid profiles");
            boolean preserved=false;
            for(String key:store.getAll().keySet())if(key.startsWith("quarantine.999.")) {
                preserved="damaged".equals(store.getString(key,""));
                store.edit().remove(key).commit();
            }
            check(preserved && vault.remove("999"),"retain previous encrypted record");
            check(vault.remove("123") && vault.load().isEmpty(),"delete");
            runOnMainSync(()->{
                for(View window:WindowInspector.getGlobalWindowViews()) {
                    View cancel=window.findViewById(android.R.id.button2);
                    if(cancel!=null && cancel.isShown())cancel.performClick();
                }
                screen.finish();
            });
            waitForIdleSync();
            // Dashboard and local tabs must never make a network request.
            vault.save(new JSONObject().put("group","dev").put("note","primary").put("login","fixture-one").put("id","101").put("mode","direct"));
            vault.save(new JSONObject().put("login","fixture-two").put("id","102").put("mode","socks5"));
            Places places=new Places(target);
            places.update("101","octo-lab/desktop",true);
            places.update("101","sample/one",true);
            places.update("101","octo-lab/mobile",false);
            places.update("102","sample/docs",true);
            places.update("102","sample/two",false);
            Places restoredPlaces=new Places(target);
            check(restoredPlaces.list("101","pins").contains("sample/one") &&
                restoredPlaces.list("102","pins").equals(java.util.List.of("sample/docs")),"per-profile pinned repositories");
            Activity dashboard=startActivitySync(new Intent(target,MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
            waitForIdleSync();
            View work=dashboard.getWindow().getDecorView();
            check(find(work,"我的工作")!=null && find(work,"Pull requests")!=null,"dashboard");
            checkHome(dashboard);
            runOnMainSync(()->find(work,"探索").performClick());
            waitForIdleSync();
            check(find(work,"搜索 GitHub")!=null,"explore");
            String first=find(work,"@fixture-one")!=null?"@fixture-one":"@fixture-two";
            LoginChecks.otherApp(this,dashboard,first.equals("@fixture-one")?"@fixture-two":"@fixture-one");
            check(find(work,first)!=null,"external authorization preserves current account");
            switchProfile(work,first.equals("@fixture-one")?"@fixture-two":"@fixture-one",true);
            check(find(work,"我的工作")!=null && find(work,"搜索 GitHub")==null,"independent workspace");
            switchProfile(work,first,false);
            check(find(work,"搜索 GitHub")!=null,"restore active tab");
            int nextStyle=dashboard.getPreferences(0).getInt("style",0)==2?10:2;
            runOnMainSync(()->((MainActivity)dashboard).appearance());
            waitForIdleSync();
            Activity rebuilt=recreate(dashboard,()->{
                for(View window:WindowInspector.getGlobalWindowViews()) {
                    if(window.findViewWithTag("style-0")==null)continue;
                    for(int i=0;i<15;++i)check(window.findViewWithTag("style-"+i)!=null,"style grid");
                    window.findViewWithTag("style-"+nextStyle).performClick();return;
                }
                throw new AssertionError("missing appearance picker");
            });
            check(rebuilt.getPreferences(0).getInt("style",-1)==nextStyle,"persist style");
            View restored=rebuilt.getWindow().getDecorView();
            check(find(restored,"搜索 GitHub")!=null && find(restored,first)!=null,"restore tab after recreation");
            runOnMainSync(()->find(restored,"首页").performClick());
            waitForIdleSync();
            check(find(restored,"我的仓库")!=null,"home");
            boolean one=first.equals("@fixture-one");
            check((restored.findViewWithTag("home-repo:sample/one")!=null)==one && (restored.findViewWithTag("home-repo:sample/two")!=null)!=one,"account-specific home");
            String next=one?"@fixture-two":"@fixture-one";
            switchProfile(restored,next,true);
            runOnMainSync(rebuilt::finish);
            waitForIdleSync();
            Activity reopened=startActivitySync(new Intent(target,MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
            waitForIdleSync();
            View landing=reopened.getWindow().getDecorView();
            check(find(landing,next)!=null && find(landing,"我的工作")!=null,"reopen last account");
            check((landing.findViewWithTag("home-repo:sample/two")!=null)==one,"reopen correct account places");
            runOnMainSync(reopened::finish);
            waitForIdleSync();
            check(places.remove("101") && places.remove("102"),"remove places");
            check(vault.remove("101") && vault.remove("102") && vault.load().isEmpty(),"clean dashboard fixtures");
            output.putString("checks","PASS-"+shape);
            finish(Activity.RESULT_OK,output);
        } catch(Throwable e) {
            output.putString("failure",android.util.Log.getStackTraceString(e));
            finish(Activity.RESULT_CANCELED,output);
        }
    }
}
