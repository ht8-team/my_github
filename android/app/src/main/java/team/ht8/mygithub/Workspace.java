package team.ht8.mygithub;

import org.json.JSONObject;
import java.util.*;

// Retained only across configuration changes. Never keep views, credentials or
// network responses here, and never serialize private drafts into saved state.
final class Workspace {
    private final Map<String,Account> accounts=new HashMap<>();
    static final class Account {
        int activeTab;
        final Map<Integer,ArrayDeque<JSONObject>> tabs=new HashMap<>();
        final Map<String,String> drafts=new HashMap<>();
        ArrayDeque<JSONObject> history(int tab) {
            return tabs.computeIfAbsent(tab,k->new ArrayDeque<>());
        }
    }
    Account forProfile(JSONObject p) {
        return accounts.computeIfAbsent(p.optString("id"),k->new Account());
    }
    void forget(JSONObject p) { accounts.remove(p.optString("id")); }
    static String draftKey(JSONObject target,String field) {
        org.json.JSONArray key=new org.json.JSONArray();
        for(String k:new String[]{"repo","number","action","sha","path","ref","side","line"})
            key.put(target.optString(k));
        return key.put(field).toString();
    }
    static boolean sameDirectory(JSONObject shown,JSONObject file) {
        if(shown==null || !"files".equals(shown.optString("op")) ||
           !"files".equals(file.optString("op")) || !file.has("path"))return false;
        String path=file.optString("path");
        int slash=path.lastIndexOf('/');
        return shown.optString("repo").equals(file.optString("repo")) &&
               shown.optString("ref").equals(file.optString("ref")) &&
               shown.optString("path").equals(slash<0?"":path.substring(0,slash));
    }
}
