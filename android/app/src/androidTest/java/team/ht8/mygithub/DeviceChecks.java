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
    @Override public void onStart() {
        Bundle output=new Bundle();
        try {
            Context target=getTargetContext();
            Activity screen=startActivitySync(new Intent(target,MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
            waitForIdleSync();
            check(screen.getResources().getConfiguration().screenWidthDp>=720 == "tablet".equals(shape),"width");
            View root=screen.getWindow().getDecorView();
            View add=find(root,"添加 GitHub 账号");
            check(add!=null && add.isShown(),"add account");
            if("tablet".equals(shape)) check(add.getWidth()<root.getWidth()/2,"two columns");
            else check(add.getWidth()>root.getWidth()/2,"single column");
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
            check(vault.remove("123") && vault.load().isEmpty(),"delete");
            output.putString("checks","PASS-"+shape);
            finish(Activity.RESULT_OK,output);
        } catch(Throwable e) {
            output.putString("failure",android.util.Log.getStackTraceString(e));
            finish(Activity.RESULT_CANCELED,output);
        }
    }
}
