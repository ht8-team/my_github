package team.ht8.mygithub;

import android.content.Context;
import java.util.*;
import org.json.*;

final class Places {
    private final Vault vault;
    private final Map<String,JSONObject> entries=new HashMap<>();
    Places(Context context) throws Exception {
        vault=new Vault(context,"places");
        for(JSONObject row:vault.load())entries.put(row.getString("id"),row);
    }
    boolean remove(String id) {
        if(!vault.remove(id))return false;
        entries.remove(id);
        return true;
    }
    List<String> list(String id,String group) {
        ArrayList<String> result=new ArrayList<>();
        JSONObject row=entries.get(id);
        JSONArray names=row==null?null:row.optJSONArray(group);
        if(names!=null)for(int i=0;i<names.length();++i)result.add(names.optString(i));
        return result;
    }
    void update(String id,String repo,boolean toggle) throws Exception {
        String group=toggle?"pins":"recent";
        List<String> names=list(id,group);
        boolean exists=names.removeIf(repo::equalsIgnoreCase);
        if(!toggle || !exists)names.add(0,repo);
        if(!toggle && names.size()>8)names.remove(names.size()-1);
        JSONObject next=new JSONObject(entries.getOrDefault(id,new JSONObject()).toString())
            .put("id",id).put(group,new JSONArray(names));
        vault.save(next);
        entries.put(id,next);
    }
}
