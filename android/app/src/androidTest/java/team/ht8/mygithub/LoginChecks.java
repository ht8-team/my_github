package team.ht8.mygithub;

import android.app.*;
import android.content.Intent;
import android.net.Uri;
import android.os.SystemClock;
import android.view.*;
import android.view.inspector.WindowInspector;
import android.widget.TextView;
import java.net.Socket;
import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.util.concurrent.atomic.AtomicReference;
import org.json.JSONObject;
import static java.nio.charset.StandardCharsets.UTF_8;

final class LoginChecks {
    private static View find(View v,String text) {
        if(!v.isShown()) return null;
        if(v instanceof TextView && ((TextView)v).getText().toString().contains(text))return v;
        if(v instanceof ViewGroup) {
            ViewGroup g=(ViewGroup)v;
            for(int i=0;i<g.getChildCount();i++) {
                View result=find(g.getChildAt(i),text);
                if(result!=null)return result;
            }
        }
        return null;
    }
    private static void dismiss(Instrumentation runner,String label,int button) {
        long deadline=SystemClock.elapsedRealtime()+12000;
        boolean[] found={false};
        do {
            runner.runOnMainSync(()->{
                for(View window:WindowInspector.getGlobalWindowViews()) {
                    if(find(window,label)==null)continue;
                    View close=window.findViewById(button);
                    if(close!=null && close.isShown()) {
                        close.performClick();found[0]=true;return;
                    }
                }
            });
            if(found[0]) {runner.waitForIdleSync();return;}
            SystemClock.sleep(100);
        } while(SystemClock.elapsedRealtime()<deadline);
        throw new AssertionError("Missing login dialog "+label);
    }

    static void otherApp(Instrumentation runner,Activity screen,String name) {
        String base="https://github.com/login/oauth/authorize?client_id=example-client&state=a%2Bb&code_challenge=fixture";
        AtomicReference<Uri> chosen=new AtomicReference<>();
        Instrumentation.ActivityMonitor monitor=new Instrumentation.ActivityMonitor(){
            @Override public Instrumentation.ActivityResult onStartActivity(Intent intent) {
                if(!Intent.ACTION_CHOOSER.equals(intent.getAction()))return null;
                Intent view=intent.getParcelableExtra(Intent.EXTRA_INTENT);
                if(view!=null && Intent.ACTION_VIEW.equals(view.getAction()) && view.hasCategory(Intent.CATEGORY_BROWSABLE))
                    chosen.set(view.getData());
                return new Instrumentation.ActivityResult(Activity.RESULT_CANCELED,null);
            }
        };
        runner.addMonitor(monitor);
        try {
            runner.runOnMainSync(()->runner.callActivityOnNewIntent(screen,new Intent(Intent.ACTION_SEND)
                .setType("text/plain").putExtra(Intent.EXTRA_TEXT,base+"&login=old&prompt=none")));
            runner.waitForIdleSync();
            runner.runOnMainSync(()->{
                for(View window:WindowInspector.getGlobalWindowViews()) {
                    if(find(window,"用哪个账号授权其他应用")==null)continue;
                    View row=find(window,name);
                    if(row==null)continue;
                    ViewParent parent=row.getParent();
                    while(parent!=null && !(parent instanceof android.widget.ListView))parent=parent.getParent();
                    if(parent==null)continue;
                    android.widget.ListView list=(android.widget.ListView)parent;
                    int position=list.getPositionForView(row);
                    if(position>=0 && list.performItemClick(row,position,list.getItemIdAtPosition(position)))return;
                }
                throw new AssertionError("missing third-party account choice");
            });
            runner.waitForIdleSync();
            dismiss(runner,"请在 GitHub 页面核对 "+name,android.R.id.button1);
            long end=SystemClock.elapsedRealtime()+12000;
            while(chosen.get()==null && SystemClock.elapsedRealtime()<end)SystemClock.sleep(80);
            if(!(base+"&prompt=select_account&login="+name.substring(1)).equals(String.valueOf(chosen.get())))
                throw new AssertionError("unexpected authorization handoff");
        } finally {runner.removeMonitor(monitor);}
    }

    // The emulator uses a test-only configuration. Intercept the external
    // browser launch, then send an OAuth denial to the real native listener.
    static void exercise(Instrumentation runner,MainActivity screen) throws Exception {
        if(!"preset-id".equals(MainActivity.deviceClient(true,"preset-id","saved-id")) ||
           !"saved-id".equals(MainActivity.deviceClient(false,"preset-id","saved-id")) ||
           !"saved-id".equals(MainActivity.deviceClient(true,"","saved-id")) ||
           !MainActivity.deviceClient(true,"","").isEmpty())
            throw new AssertionError("unexpected OAuth App selection");
        JSONObject config=new JSONObject(new String(MainActivity.call("{}".getBytes(UTF_8),
            "{\"op\":\"loginConfig\"}".getBytes(UTF_8),new byte[0]),UTF_8));
        boolean fixture="https://login.example.test".equals(config.optString("origin"));
        if(!fixture && !config.optString("client").isEmpty())
            throw new AssertionError("Login checks require an empty or fixture configuration");
        AtomicReference<Uri> target=new AtomicReference<>();
        Instrumentation.ActivityMonitor monitor=new Instrumentation.ActivityMonitor(){
            @Override public Instrumentation.ActivityResult onStartActivity(Intent intent) {
                if(!Intent.ACTION_CHOOSER.equals(intent.getAction()))return null;
                Intent view=intent.getParcelableExtra(Intent.EXTRA_INTENT);
                if(view==null || !Intent.ACTION_VIEW.equals(view.getAction()) || !view.hasCategory(Intent.CATEGORY_BROWSABLE))
                    throw new AssertionError("missing browser choice");
                target.set(view.getData());
                return new Instrumentation.ActivityResult(Activity.RESULT_CANCELED,null);
            }
        };
        runner.addMonitor(monitor);
        try {
            runner.runOnMainSync(()->{
                View button=find(screen.getWindow().getDecorView(),"用 GitHub 账号登录");
                if(button!=null) button.performClick();
            });
            runner.waitForIdleSync();
            if(fixture) {
                Uri url=target.get();
                if(url==null || !"https".equals(url.getScheme()) || !"github.com".equals(url.getHost()) ||
                   !"/login/oauth/authorize".equals(url.getPath()) || !"localfixture".equals(url.getQueryParameter("client_id")) ||
                   !"select_account".equals(url.getQueryParameter("prompt")) ||
                   !"S256".equals(url.getQueryParameter("code_challenge_method")) ||
                   !"read:user".equals(url.getQueryParameter("scope")) || url.getQueryParameter("client_secret")!=null)
                    throw new AssertionError("unexpected browser launch");
                Uri callback=Uri.parse(url.getQueryParameter("redirect_uri"));
                if(!"127.0.0.1".equals(callback.getHost()) || !"/callback".equals(callback.getPath()))
                    throw new AssertionError("unexpected callback");
                try(Socket s=new Socket("127.0.0.1",callback.getPort())) {
                    s.setSoTimeout(12000);
                    String request="GET /callback?error=access_denied&state="+url.getQueryParameter("state")+
                        " HTTP/1.1\r\nHost: "+callback.getAuthority()+"\r\nConnection: close\r\n\r\n";
                    s.getOutputStream().write(request.getBytes(UTF_8));
                    String line=new BufferedReader(new InputStreamReader(s.getInputStream(),UTF_8)).readLine();
                    if(!"HTTP/1.1 200 OK".equals(line))throw new AssertionError("callback rejected");
                }
                dismiss(runner,"GitHub 未授权此次登录",android.R.id.button1);
            } else {
                dismiss(runner,"首次设置 GitHub 登录",android.R.id.button2);
                if(target.get()!=null)throw new AssertionError("external launch without settings");
            }
            dismiss(runner,"设备码登录与设置",android.R.id.button2);
            if(!new Vault(screen).load().isEmpty())throw new AssertionError("unexpected account saved");
        } finally { runner.removeMonitor(monitor); }
    }
}
