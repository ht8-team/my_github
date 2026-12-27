package team.ht8.mygithub;

import android.app.*;
import android.content.Intent;
import android.os.Bundle;
import android.view.*;
import android.widget.*;
import java.util.*;
import java.util.concurrent.*;
import org.json.JSONObject;
import static java.nio.charset.StandardCharsets.UTF_8;

// Drive the production dialog with synthetic records. Capture encrypted bytes
// before the document picker so no account or external storage is needed.
public final class BackupChecks extends Instrumentation {
    @Override public void onCreate(Bundle args) { start(); }

    private static void fields(View view,List<EditText> inputs) {
        if(view instanceof EditText) inputs.add((EditText)view);
        if(view instanceof ViewGroup) {
            ViewGroup group=(ViewGroup)view;
            for(int i=0;i<group.getChildCount();++i) fields(group.getChildAt(i),inputs);
        }
    }
    private static boolean contains(View view,String text) {
        if(view instanceof TextView && text.contentEquals(((TextView)view).getText())) return true;
        if(view instanceof ViewGroup) {
            ViewGroup group=(ViewGroup)view;
            for(int i=0;i<group.getChildCount();++i) if(contains(group.getChildAt(i),text)) return true;
        }
        return false;
    }
    static int exercise(Instrumentation runner,MainActivity activity) throws Exception {
        List<JSONObject> records=Collections.singletonList(new JSONObject().put("id","12").put("login","sample").put("token","fixture-only"));
        String longPass=new String(new char[8192]).replace('\0','x');
        String[][] cases={{"","","请输入备份密码"},{"a","b","两次输入的密码不一致"},
                          {"7","7",""},{"短","短",""},{longPass,longPass,""}};
        int passed=0;
        for(String[] test:cases) {
            BlockingQueue<byte[]> saved=new LinkedBlockingQueue<>();
            boolean[] submitted={false};
            runner.runOnMainSync(()->{
                AlertDialog dialog=activity.exportZip(records,saved::add);
                View root=dialog.getWindow().getDecorView();
                ArrayList<EditText> inputs=new ArrayList<>();
                fields(root,inputs);
                if(inputs.size()!=2) {dialog.dismiss();return;}
                for(int i=0;i<2;i++) {
                    inputs.get(i).setText(test[i]);
                    if(!test[i].contentEquals(inputs.get(i).getText())) {dialog.dismiss();return;}
                }
                Button submit=dialog.getButton(AlertDialog.BUTTON_POSITIVE);
                submit.performClick();
                if(test[2].isEmpty()) submitted[0]=!submit.isEnabled();
                else {
                    submitted[0]=dialog.isShowing() && submit.isEnabled() && contains(root,test[2]);
                    dialog.dismiss();
                }
            });
            if(!submitted[0]) throw new AssertionError("export dialog case "+(passed+1));
            if(test[2].isEmpty()) {
                byte[] zip=saved.poll(10,TimeUnit.SECONDS);
                if(zip==null || zip.length<32 || zip[0]!='P' || zip[1]!='K' || (zip[6]&1)==0 ||
                   new String(zip,UTF_8).contains("fixture-only")) throw new AssertionError("encrypted archive");
                byte[] plain=MainActivity.restore(zip,test[0].getBytes(UTF_8));
                if(plain==null || !new String(plain,UTF_8).contains("fixture-only") ||
                    MainActivity.restore(zip,"incorrect".getBytes(UTF_8))!=null)throw new AssertionError("ZIP recovery");
                Arrays.fill(plain,(byte)0);
            } else if(!saved.isEmpty()) throw new AssertionError("unexpected export");
            ++passed;
        }
        return passed;
    }

    @Override public void onStart() {
        Bundle result=new Bundle();
        try {
            if(!"team.ht8.mygithub.checks".equals(getTargetContext().getPackageName()))
                throw new AssertionError("isolated package required");
            MainActivity screen=(MainActivity)startActivitySync(new Intent(getTargetContext(),MainActivity.class)
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
            waitForIdleSync();
            int passed=exercise(this,screen);
            JSONObject config=new JSONObject(new String(MainActivity.call("{}".getBytes(UTF_8),
                "{\"op\":\"loginConfig\"}".getBytes(UTF_8),new byte[0]),UTF_8));
            if(config.optString("client").isEmpty()) {
                LoginChecks.exercise(this,screen);
                // LoginChecks verifies that cancellation leaves the vault empty.
                ++passed;
            }
            runOnMainSync(screen::finish);
            result.putString("stream","\nVerified empty, mismatch, single ASCII, single Unicode, 8192 characters\nOK ("+passed+" tests)\n");
            finish(Activity.RESULT_OK,result);
        } catch(Throwable e) {
            result.putString("failure",android.util.Log.getStackTraceString(e));
            finish(Activity.RESULT_CANCELED,result);
        }
    }
}
