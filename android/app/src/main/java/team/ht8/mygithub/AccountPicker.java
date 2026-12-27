package team.ht8.mygithub;

import android.app.*;
import android.text.*;
import android.view.*;
import android.widget.*;
import org.json.JSONObject;
import java.util.*;
import java.util.function.Consumer;

// Only display account metadata. Never use a serialized profile as a list item.
final class AccountPicker {
    static String identity(JSONObject p) {
        return (p.has("sshRepo")?"":"@")+p.optString("login");
    }
    static String route(JSONObject p) {
        String mode=p.optString("mode","direct");
        return "direct".equals(mode)?"直连":mode.toUpperCase(Locale.ROOT);
    }
    static String subtitle(JSONObject p) {
        String group=p.optString("group"),note=p.optString("note");
        return (group.isEmpty()?"":group+"  ·  ")+(note.isEmpty()?"":note+"  ·  ")+route(p);
    }
    static boolean matches(JSONObject p,String filter,String group) {
        return (group.isEmpty() || group.equals(p.optString("group"))) &&
            (identity(p)+" "+subtitle(p)).toLowerCase(Locale.ROOT).contains(filter.trim().toLowerCase(Locale.ROOT));
    }
    static void show(Activity host,List<JSONObject> all,JSONObject current,Consumer<JSONObject> select,
                     Consumer<JSONObject> edit,Runnable add,Runnable proxies) {
        int pad=Math.round(16*host.getResources().getDisplayMetrics().density);
        LinearLayout panel=new LinearLayout(host);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setPadding(pad,0,pad,0);
        EditText query=new EditText(host);
        query.setSingleLine();query.setHint("搜索账号、备注或分组");query.setSaveEnabled(false);
        panel.addView(query);
        TreeSet<String> names=new TreeSet<>();
        for(JSONObject p:all)if(!p.optString("group").isEmpty())names.add(p.optString("group"));
        ArrayList<String> values=new ArrayList<>(names);
        values.add(0,"全部分组 · "+all.size()+" 个账号");
        Spinner group=new Spinner(host);
        group.setAdapter(new ArrayAdapter<>(host,android.R.layout.simple_spinner_dropdown_item,values));
        panel.addView(group,-1,pad*3);
        ListView list=new ListView(host);
        ArrayList<JSONObject> visible=new ArrayList<>();
        BaseAdapter adapter=new BaseAdapter() {
            public int getCount(){return visible.size();}
            public JSONObject getItem(int i){return visible.get(i);}
            public long getItemId(int i){return i;}
            public View getView(int i,View recycled,ViewGroup parent){
                View row=recycled==null?host.getLayoutInflater().inflate(android.R.layout.simple_list_item_2,parent,false):recycled;
                JSONObject p=getItem(i);
                TextView title=row.findViewById(android.R.id.text1),sub=row.findViewById(android.R.id.text2);
                title.setText(identity(p)+(p==current?"   ·   当前账号":""));
                IdentityIcon.attach(title,p.optString("login"),false);
                sub.setText(subtitle(p));return row;
            }
        };
        list.setAdapter(adapter);
        TextView empty=new TextView(host);empty.setText("没有匹配的账号");empty.setGravity(Gravity.CENTER);
        panel.addView(empty,-1,pad*3);list.setEmptyView(empty);
        panel.addView(list,new LinearLayout.LayoutParams(-1,-2));
        Runnable refresh=()->{
            int position=group.getSelectedItemPosition();
            visible.clear();
            for(JSONObject p:all)if(matches(p,query.getText().toString(),position>0?values.get(position):""))visible.add(p);
            adapter.notifyDataSetChanged();
        };
        group.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){
            public void onItemSelected(AdapterView<?> a,View v,int i,long id){refresh.run();}
            public void onNothingSelected(AdapterView<?> a){}
        });
        query.addTextChangedListener(new TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){}
            public void afterTextChanged(Editable s){refresh.run();}
        });
        refresh.run();
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle("切换账号 · 长按编辑").setView(panel)
            .setPositiveButton("添加账号",(d,i)->add.run()).setNeutralButton("代理管理",(d,i)->proxies.run())
            .setNegativeButton("关闭",null).create();
        list.setOnItemClickListener((a,v,i,id)->{JSONObject p=visible.get(i);dialog.dismiss();select.accept(p);});
        list.setOnItemLongClickListener((a,v,i,id)->{JSONObject p=visible.get(i);dialog.dismiss();edit.accept(p);return true;});
        dialog.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN);
        dialog.show();
    }
}
