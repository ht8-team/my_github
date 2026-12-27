package team.ht8.mygithub;

import android.content.Context;
import android.graphics.Typeface;
import android.text.*;
import android.view.*;
import android.widget.*;
import org.json.*;
import java.util.*;

// UI-only state. The request's repository, original blob and selected diff line
// are captured before editing and cannot be replaced by a subsequent selection.
final class OperationForm extends LinearLayout {
    private final JSONObject target;
    private final Map<String,String> drafts;
    private final List<String> keys=new ArrayList<>();
    private final EditText path,title,body;
    private final boolean file,dispatch;
    private EditText field(String name,String hint,String initial,boolean multiline) {
        EditText input=new EditText(getContext());
        input.setTextSize(15);input.setHint(hint);
        input.setSaveEnabled(false);input.setImportantForAutofill(IMPORTANT_FOR_AUTOFILL_NO);
        if(!multiline)input.setSingleLine();
        else {
            input.setMinLines(file?8:3);
            input.setGravity(Gravity.TOP|Gravity.START);
            if(file || dispatch) {
                input.setTypeface(Typeface.MONOSPACE);
                input.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_FLAG_MULTI_LINE|InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
                input.setTextDirection(TEXT_DIRECTION_LTR);
            }
        }
        String key=Workspace.draftKey(target,name);
        keys.add(key);
        input.setText(drafts.getOrDefault(key,initial));
        input.addTextChangedListener(new TextWatcher(){
            public void beforeTextChanged(CharSequence s,int a,int b,int c){}
            public void onTextChanged(CharSequence s,int a,int b,int c){}
            public void afterTextChanged(Editable value) {
                if(value.length()==0 && initial.isEmpty())drafts.remove(key);
                else drafts.put(key,value.toString());
            }
        });
        addView(input,new LayoutParams(-1,-2));
        return input;
    }
    OperationForm(Context context,JSONObject next,String original,Map<String,String> drafts) {
        super(context);
        setOrientation(VERTICAL);
        this.target=next;this.drafts=drafts;
        String action=next.optString("action");
        file=action.equals("createFile") || action.equals("editFile");
        dispatch=action.equals("dispatch");
        if(next.has("context")) {
            TextView snippet=new TextView(context);
            snippet.setTypeface(Typeface.MONOSPACE);snippet.setTextIsSelectable(true);
            snippet.setText(next.optString("context"));addView(snippet);
        }
        path=action.equals("createFile")?field("path","文件路径，例如 docs/start.md","",false):null;
        title=file?field("title","提交说明","",false):
            dispatch?field("title","分支或标签",next.optString("ref"),false):null;
        body=next.optString("input").isEmpty()?null:field("body",next.optString("input"),
            original.replace("\r\n","\n"),true);
    }
    JSONObject request(String id) {
        String value=body==null?"":body.getText().toString();
        if(!file)value=value.trim();
        if(body!=null && value.isEmpty() && !file && !dispatch && !"approve".equals(target.optString("action")))
            throw new IllegalArgumentException("请填写"+target.optString("input"));
        try {
            JSONObject q=new JSONObject(target.toString()).put("confirmedId",id).put("body",value);
            q.remove("context");
            if(path!=null) {
                String name=path.getText().toString().trim();
                if(name.isEmpty())throw new IllegalArgumentException("请输入仓库内的文件路径");
                q.put("path",name);
            }
            if(title!=null) {
                String text=title.getText().toString().trim();
                if(text.isEmpty())throw new IllegalArgumentException(file?"请填写提交说明":"请填写分支或标签");
                q.put("title",text);
            }
            return q;
        } catch(JSONException e){throw new IllegalArgumentException("操作信息无效");}
    }
    String summary(JSONObject q) {
        if(file)return (path==null?"":"\n"+q.optString("path"))+"\n提交说明  "+q.optString("title")+
            (q.optString("body").isEmpty()?"\n将提交空文件":"\n将直接提交到当前分支");
        return (dispatch?"\n运行分支或标签  "+q.optString("title"):"")+"\n"+q.optString("body");
    }
    void busy(boolean busy) {
        for(int i=0;i<getChildCount();i++)getChildAt(i).setEnabled(!busy);
    }
    void clear(){for(String key:keys)drafts.remove(key);}
}
