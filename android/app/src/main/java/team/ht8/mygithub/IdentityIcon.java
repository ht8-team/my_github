package team.ht8.mygithub;

import android.graphics.*;
import android.graphics.drawable.BitmapDrawable;
import android.widget.TextView;
import java.util.Locale;

// Generated locally. No additional network or image account cache.
final class IdentityIcon {
    private static final int[] COLORS={0xff285ca7,0xff167267,0xff6b4dad,0xffa34365,0xff825323};
    static void attach(TextView label,String name,boolean repo) {
        float density=label.getResources().getDisplayMetrics().density;
        int size=Math.round((repo?24:30)*density);
        Bitmap image=Bitmap.createBitmap(size,size,Bitmap.Config.ARGB_8888);
        Canvas c=new Canvas(image);c.scale(size/32f,size/32f);
        Paint paint=new Paint(Paint.ANTI_ALIAS_FLAG);
        paint.setColor(COLORS[Math.floorMod(name.toLowerCase(Locale.ROOT).hashCode(),COLORS.length)]);
        if(repo) {
            c.drawRoundRect(1,1,31,31,8,8,paint);
            paint.setStyle(Paint.Style.STROKE);paint.setStrokeWidth(1.7f);paint.setColor(Color.WHITE);
            c.drawRoundRect(9,7,23,25,2,2,paint);
            c.drawLine(9,20,23,20,paint);c.drawLine(13,7,13,20,paint);
        } else {
            c.drawCircle(16,16,16,paint);
            paint.setColor(Color.WHITE);paint.setTextAlign(Paint.Align.CENTER);
            paint.setTypeface(Typeface.DEFAULT_BOLD);paint.setTextSize(16);
            String initial=name.isEmpty()?"?":name.substring(0,name.offsetByCodePoints(0,1)).toUpperCase(Locale.ROOT);
            c.drawText(initial,16,16-(paint.ascent()+paint.descent())/2,paint);
        }
        BitmapDrawable icon=new BitmapDrawable(label.getResources(),image);
        icon.setBounds(0,0,size,size);
        label.setCompoundDrawablesRelative(icon,null,null,null);
        label.setCompoundDrawablePadding(Math.round(9*density));
    }
}
