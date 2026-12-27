package team.ht8.mygithub;

import android.content.Context;
import android.text.*;
import android.view.*;
import android.widget.*;
import org.json.*;
import java.util.*;
import java.util.function.Consumer;

// Virtualized directory, independent of the document preview. Only the filter
// and the visible row offset travel with the navigation entry.
final class FilePane extends LinearLayout {
    private final EditText filter;
    private final ListView rows;
    private final List<JSONObject> matches=new ArrayList<>();
    private JSONArray items=new JSONArray();
    private JSONObject directory;
    private Consumer<JSONObject> open;

    FilePane(Context context) {
        super(context);
        setOrientation(VERTICAL);
        filter=new EditText(context);
        filter.setSingleLine();filter.setSaveEnabled(false);filter.setTextSize(15);
        filter.setHint("在此目录筛选文件");
        int unit=Math.round(getResources().getDisplayMetrics().density*48);
        addView(filter,new LayoutParams(-1,unit));
        rows=new ListView(context);
        rows.setSaveEnabled(false);
        TextView empty=new TextView(context);
        empty.setText("没有匹配的文件");empty.setGravity(Gravity.CENTER);
        addView(empty,new LayoutParams(-1,unit));
        rows.setEmptyView(empty);
        addView(rows,new LayoutParams(-1,0,1));
        BaseAdapter adapter=new BaseAdapter() {
            public int getCount(){return matches.size();}
            public JSONObject getItem(int i){return matches.get(i);}
            public long getItemId(int i){return i;}
            public View getView(int i,View recycled,ViewGroup parent) {
                View row=recycled==null?LayoutInflater.from(context).inflate(android.R.layout.simple_list_item_2,parent,false):recycled;
                JSONObject item=getItem(i);
                TextView title=row.findViewById(android.R.id.text1),size=row.findViewById(android.R.id.text2);
                title.setSingleLine();title.setEllipsize(TextUtils.TruncateAt.MIDDLE);
                title.setText(item.optString("title"));size.setText(item.optString("detail"));
                return row;
            }
        };
        rows.setAdapter(adapter);
        rows.setOnItemClickListener((a,v,i,id)->{
            if(open!=null && i<matches.size())open.accept(matches.get(i).optJSONObject("next"));
        });
        filter.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){}
            public void afterTextChanged(Editable text) {
                String term=text.toString().trim().toLowerCase(Locale.ROOT);
                matches.clear();
                for(int i=0;i<items.length();i++) {
                    JSONObject item=items.optJSONObject(i);
                    if(item.optString("title").toLowerCase(Locale.ROOT).contains(term))matches.add(item);
                }
                adapter.notifyDataSetChanged();
                rows.setSelection(0);
            }
        });
        setVisibility(GONE);
    }

    void remember() {
        if(directory==null)return;
        try {
            directory.put("filter",filter.getText().toString());
            if(rows.getChildCount()>0) {
                directory.put("position",rows.getFirstVisiblePosition());
                directory.put("offset",rows.getChildAt(0).getTop());
            }
        } catch(JSONException ignored){}
    }
    void clear() {
        remember();
        directory=null;open=null;items=new JSONArray();filter.setText("");
        setVisibility(GONE);
    }
    void show(JSONObject q,JSONArray data,Consumer<JSONObject> onOpen) {
        directory=q;items=data;open=onOpen;
        setVisibility(VISIBLE);
        filter.setText(q.optString("filter",""));
        rows.setSelectionFromTop(Math.max(0,Math.min(matches.size()-1,q.optInt("position"))),q.optInt("offset"));
    }
}
