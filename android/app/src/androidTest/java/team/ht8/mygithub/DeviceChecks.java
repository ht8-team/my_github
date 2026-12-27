package team.ht8.mygithub;

import android.app.*;
import android.content.*;
import android.os.Bundle;
import android.view.*;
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
            runOnMainSync(()->add.performClick());
            waitForIdleSync();
            check(!screen.hasWindowFocus(),"account editor");
            byte[] invalid=MainActivity.call("{}".getBytes(UTF_8),"{\"op\":\"check\"}".getBytes(UTF_8),
                Vault.roots(target).getBytes(UTF_8));
            JSONObject reply=new JSONObject(new String(invalid,UTF_8));
            check(!reply.getBoolean("ok") && reply.getString("error").contains("令牌"),"JNI validation");
            Vault vault=new Vault(target);
            JSONObject fake=new JSONObject().put("id","123").put("token","fixture-only");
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
