package team.ht8.mygithub;

import android.app.*;
import android.text.*;
import android.view.*;
import android.widget.*;
import org.json.*;
import java.util.*;
import java.util.function.Consumer;

final class ProxyLibrary {
    interface Probe {void run(JSONObject route,Consumer<JSONObject> done);}
    private final Activity host;
    private final Vault store;
    private final Probe probe;
    private final int pad;
    ProxyLibrary(Activity host,Probe probe) {
        this.host=host;this.probe=probe;store=new Vault(host,true);
        pad=Math.round(16*host.getResources().getDisplayMetrics().density);
    }
    private void error(String message) {Toast.makeText(host,message,Toast.LENGTH_LONG).show();}
    void show(Consumer<JSONObject> use) {
        ArrayList<JSONObject> routes;
        try {routes=store.load();} catch(Exception e) {error("无法读取代理库");return;}
        if(store.failedCount()>0)error("有 "+store.failedCount()+" 个代理配置不可用");
        routes.sort(Comparator.comparing(r->r.optString("name"),String.CASE_INSENSITIVE_ORDER));
        ArrayList<String> labels=new ArrayList<>();
        for(JSONObject p:routes)labels.add(p.optString("name")+"  ·  "+AccountPicker.route(p)+"\n"+
            p.optString("host")+":"+p.optInt("port"));
        labels.add("＋ 新建代理");
        new AlertDialog.Builder(host).setTitle(use==null?"代理管理":"选择代理 · 复制到当前档案")
            .setItems(labels.toArray(new String[0]),(d,i)->{
                if(i==routes.size()){edit(null,use);return;}
                JSONObject route=routes.get(i);
                if(use!=null)use.accept(route);else edit(route,null);
            }).setNegativeButton("关闭",null).show();
    }
    private EditText field(LinearLayout box,String hint,String value,boolean secret) {
        EditText input=new EditText(host);
        input.setHint(hint);input.setSingleLine();input.setSaveEnabled(false);
        input.setImportantForAutofill(View.IMPORTANT_FOR_AUTOFILL_NO);
        if(secret)input.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_PASSWORD);
        input.setText(value);box.addView(input,-1,pad*3);return input;
    }
    private void edit(JSONObject old,Consumer<JSONObject> use) {
        JSONObject source=old==null?new JSONObject():old;
        LinearLayout box=new LinearLayout(host);box.setOrientation(LinearLayout.VERTICAL);box.setPadding(pad,0,pad,pad);
        EditText name=field(box,"配置名称",source.optString("name"),false);
        Spinner mode=new Spinner(host);
        mode.setAdapter(new ArrayAdapter<>(host,android.R.layout.simple_spinner_dropdown_item,new String[]{"HTTP","SOCKS5"}));
        mode.setSelection("socks5".equals(source.optString("mode"))?1:0);box.addView(mode,-1,pad*3);
        EditText server=field(box,"代理主机",source.optString("host"),false);
        EditText port=field(box,"端口",source.optString("port"),false);
        port.setInputType(InputType.TYPE_CLASS_NUMBER);
        EditText user=field(box,"代理用户名（可选）",source.optString("user"),false);
        EditText pass=field(box,"代理密码",source.optString("password"),true);
        TextView info=new TextView(host);
        info.setText("测试仅访问 GitHub 公共接口。配置保存到本机，编辑或删除不会修改已绑定的账号。");
        box.addView(info);
        ScrollView scroll=new ScrollView(host);scroll.addView(box);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(old==null?"新建代理":"编辑代理").setView(scroll)
            .setNegativeButton("取消",null).setNeutralButton("测试连接",null)
            .setPositiveButton(use==null?"保存":"保存并使用",null).create();
        Button remove=new Button(host);remove.setText("删除此代理");
        if(old!=null)box.addView(remove);
        remove.setOnClickListener(v->new AlertDialog.Builder(host).setTitle("删除此代理？")
            .setMessage("已有账号保留独立副本。").setNegativeButton("取消",null)
            .setPositiveButton("删除",(d,i)->{
                if(store.remove(source.optString("id"))){dialog.dismiss();show(use);}
                else info.setText("删除失败");
            }).show());
        dialog.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);dialog.show();
        for(int action:new int[]{-1,-3})dialog.getButton(action).setOnClickListener(v->{
            try {
                String title=name.getText().toString().trim(),address=server.getText().toString().trim();
                int n=Integer.parseInt(port.getText().toString());
                if(address.isEmpty() || n<1 || n>65535)throw new NumberFormatException();
                if(action==-1 && title.isEmpty()){info.setText("请填写配置名称");return;}
                JSONObject route=new JSONObject().put("id",source.optString("id",UUID.randomUUID().toString()))
                    .put("name",title).put("mode",mode.getSelectedItemPosition()==0?"http":"socks5")
                    .put("host",address).put("port",n).put("user",user.getText().toString())
                    .put("password",pass.getText().toString());
                if(action==-1) {
                    store.save(route);dialog.dismiss();
                    if(use!=null)use.accept(route);else show(null);
                    return;
                }
                View[] controls={mode,name,server,port,user,pass,remove,dialog.getButton(-1),dialog.getButton(-3)};
                for(View control:controls)control.setEnabled(false);
                info.setText("正在通过代理连接 GitHub…");
                probe.run(route,r->{
                    if(!dialog.isShowing())return;
                    for(View control:controls)control.setEnabled(true);
                    info.setText(r.optBoolean("ok")?"已连接 GitHub · "+r.optLong("ms")+" ms":r.optString("error"));
                });
            } catch(NumberFormatException ignored){info.setText("请检查主机和端口（1–65535）");}
            catch(Exception e){info.setText("无法保存代理配置");}
        });
    }
}
