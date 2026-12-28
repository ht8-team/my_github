package team.ht8.mygithub;

import android.content.Context;
import android.content.SharedPreferences;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.util.Base64;
import org.json.JSONObject;
import java.io.File;
import java.io.IOException;
import java.io.FileOutputStream;
import java.security.KeyStore;
import java.util.Collections;
import java.util.ArrayList;
import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;
import static java.nio.charset.StandardCharsets.UTF_8;

final class Vault {
    private final SharedPreferences store;
    private final ArrayList<String> unavailable = new ArrayList<>();
    int failedCount() {return unavailable.size();}
    private static final String ALIAS = "mygithub.profiles.v1";
    private final String domain;
    Vault(Context context) {this(context,false);}
    Vault(Context context,boolean routes) {
        this(context,routes?"routes":"profiles");
    }
    Vault(Context context,String name) {
        domain=switch(name) {
            case "backup-key" -> "backup-key:";
            case "routes" -> "route:";
            case "profiles" -> "";
            case "places" -> "places:";
            default -> throw new IllegalArgumentException();
        };
        store=context.getSharedPreferences(name,Context.MODE_PRIVATE);
    }

    private SecretKey key() throws Exception {
        KeyStore keys = KeyStore.getInstance("AndroidKeyStore");
        keys.load(null);
        if (keys.containsAlias(ALIAS)) return (SecretKey) keys.getKey(ALIAS, null);
        KeyGenerator gen = KeyGenerator.getInstance("AES", "AndroidKeyStore");
        gen.init(new KeyGenParameterSpec.Builder(ALIAS,
            KeyProperties.PURPOSE_ENCRYPT | KeyProperties.PURPOSE_DECRYPT)
            .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
            .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).build());
        return gen.generateKey();
    }

    ArrayList<JSONObject> load() throws Exception {
        ArrayList<JSONObject> all = new ArrayList<>();
        unavailable.clear();
        for (String id : store.getAll().keySet()) {
            if(id.startsWith("quarantine."))continue;
            try {
                all.add(decrypt(id));
            } catch(Exception invalid) {
                unavailable.add(id);
            }
        }
        return all;
    }
    private JSONObject decrypt(String id) throws Exception {
            String[] parts = store.getString(id, "").split(":");
            Cipher cipher = Cipher.getInstance("AES/GCM/NoPadding");
            cipher.init(Cipher.DECRYPT_MODE, key(), new GCMParameterSpec(128, Base64.decode(parts[0], 0)));
            cipher.updateAAD((domain+id).getBytes(UTF_8));
            JSONObject p=new JSONObject(new String(cipher.doFinal(Base64.decode(parts[1], 0)), UTF_8));
            if(!id.equals(p.getString("id")))throw new IOException("Account mismatch");
            return p;
    }

    void save(JSONObject p) throws Exception {
        String id = p.getString("id");
        Cipher cipher = Cipher.getInstance("AES/GCM/NoPadding");
        cipher.init(Cipher.ENCRYPT_MODE, key());
        cipher.updateAAD((domain+id).getBytes(UTF_8));
        String record = Base64.encodeToString(cipher.getIV(), Base64.NO_WRAP) + ":" +
            Base64.encodeToString(cipher.doFinal(p.toString().getBytes(UTF_8)), Base64.NO_WRAP);
        SharedPreferences.Editor edit=store.edit();
        if(unavailable.contains(id)) {
            String previous=store.getString(id,null);
            if(previous!=null)edit.putString("quarantine."+id+"."+java.util.UUID.randomUUID(),previous);
        }
        if(!edit.putString(id,record).commit())throw new IOException();
        unavailable.remove(id);
    }
    boolean remove(String id) { return store.edit().remove(id).commit(); }

    // OpenSSL in the native library needs PEM roots. Export public system anchors only.
    private static boolean exported;
    static synchronized String roots(Context context) throws Exception {
        File target = new File(context.getCacheDir(), "roots.pem");
        if (exported && target.length() > 0) return target.getPath();
        KeyStore roots = KeyStore.getInstance("AndroidCAStore");
        roots.load(null);
        File tmp = File.createTempFile("ca-", ".pem", context.getCacheDir());
        try (FileOutputStream file = new FileOutputStream(tmp)) {
            for (String name : Collections.list(roots.aliases())) {
                if (!name.startsWith("system:")) continue;
                file.write("-----BEGIN CERTIFICATE-----\n".getBytes(UTF_8));
                file.write(Base64.encode(roots.getCertificate(name).getEncoded(), Base64.DEFAULT));
                file.write("-----END CERTIFICATE-----\n".getBytes(UTF_8));
            }
        }
        if (tmp.length() == 0 || !tmp.renameTo(target)) throw new java.io.IOException();
        exported=true;
        return target.getPath();
    }
}
