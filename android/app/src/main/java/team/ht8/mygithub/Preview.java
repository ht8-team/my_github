package team.ht8.mygithub;

import android.graphics.Typeface;
import android.text.SpannableStringBuilder;
import android.text.style.*;
import java.util.regex.*;

// Offline formatting only. Never load HTML or remote images from a repository.
final class Preview {
    private static final Pattern CODE=Pattern.compile("\\b(class|public|private|static|final|int|void|return|if|else|while|for|true|false|null|def|function|const|let|import|include|auto|namespace|struct|enum|val|var|fun)\\b");
    private static final Pattern MARK=Pattern.compile("`([^`\\n]+)`|\\*\\*([^*\\n]+)\\*\\*");
    static CharSequence runs(org.json.JSONArray parts,int accent) {
        SpannableStringBuilder out=new SpannableStringBuilder();
        for(int i=0;i<parts.length();i++) {
            org.json.JSONArray part=parts.optJSONArray(i);
            int mask=part.optInt(0),start=out.length();
            out.append(part.optString(1));
            int end=out.length();
            if(start==end)continue;
            if((mask&3)!=0)out.setSpan(new StyleSpan(mask&3),start,end,33);
            if((mask&4)!=0)out.setSpan(new TypefaceSpan("monospace"),start,end,33);
            if((mask&8)!=0)out.setSpan(new StrikethroughSpan(),start,end,33);
            if((mask&16)!=0)out.setSpan(new RelativeSizeSpan(1.32f),start,end,33);
            if((mask&32)!=0)out.setSpan(new UnderlineSpan(),start,end,33);
            if((mask&96)!=0)out.setSpan(new ForegroundColorSpan(accent),start,end,33);
        }
        return out;
    }
    static CharSequence format(String text,String kind,int accent) {
        return format(text,kind,accent,false);
    }
    static CharSequence format(String text,String kind,int accent,boolean dark) {
        if(text.length()>128*1024 || kind.equals("log"))return text;
        SpannableStringBuilder out=new SpannableStringBuilder();
        boolean fenced=false, first=true;
        int spans=0;
        for(String line:text.split("\n",-1)) {
            if(!first)out.append('\n');
            first=false;
            int start=out.length();
            if(spans>3000) {out.append(line);continue;}
            if(kind.equals("md")) {
                if(line.startsWith("~~~") || line.startsWith("```")) {fenced=!fenced;continue;}
                if(fenced) {
                    out.append(line);
                    if(!line.isEmpty())out.setSpan(new TypefaceSpan("monospace"),start,out.length(),33);
                    spans++;continue;
                }
                int h=0;
                while(h<line.length() && h<6 && line.charAt(h)=='#')h++;
                if(h>0 && line.length()>h+1 && line.charAt(h)==' ') {
                    out.append(line.substring(h+1));
                    out.setSpan(new RelativeSizeSpan(h==1?1.45f:1.2f),start,out.length(),33);
                    out.setSpan(new StyleSpan(Typeface.BOLD),start,out.length(),33);spans+=2;continue;
                }
                if(line.startsWith("- ") || line.startsWith("* "))line="• "+line.substring(2);
                Matcher m=MARK.matcher(line);int pos=0;
                while(spans<3000 && m.find()) {
                    out.append(line,pos,m.start());int p=out.length();
                    boolean code=m.group(1)!=null;
                    out.append(m.group(code?1:2));
                    out.setSpan(code?new TypefaceSpan("monospace"):new StyleSpan(Typeface.BOLD),p,out.length(),33);
                    spans++;pos=m.end();
                }
                out.append(line,pos,line.length());
            } else {
                out.append(line);
                if(kind.equals("diff")) {
                    int c=line.startsWith("+")?(dark?0xff7ee787:0xff116329):
                          line.startsWith("-")?(dark?0xffff938a:0xffb42318):line.startsWith("@@")?accent:0;
                    if(c!=0){out.setSpan(new ForegroundColorSpan(c),start,out.length(),33);spans++;}
                } else {
                    Matcher m=CODE.matcher(line);
                    while(spans<3000 && m.find()) {
                        out.setSpan(new ForegroundColorSpan(accent),start+m.start(),start+m.end(),33);spans++;
                    }
                }
            }
        }
        return out;
    }
}
