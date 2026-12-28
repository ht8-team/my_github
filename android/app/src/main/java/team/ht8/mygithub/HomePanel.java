package team.ht8.mygithub;

import android.content.Context;
import android.graphics.Typeface;
import android.text.*;
import android.text.style.*;
import android.view.*;
import android.widget.*;
import java.util.List;
import java.util.function.Consumer;

// Only local, per-account shortcuts. Remote content belongs to the destination page.
final class HomePanel {
    private final Context context;
    private final LinearLayout column;
    private final int ink,muted,rule;
    HomePanel(LinearLayout column,int ink,int muted,int rule) {
        this.column=column;context=column.getContext();
        this.ink=ink;this.muted=muted;this.rule=rule;
    }
    private int dp(int size){return Math.round(size*context.getResources().getDisplayMetrics().density);}
    private TextView text(CharSequence label,int size) {
        TextView view=new TextView(context);
        view.setText(label);view.setTextSize(size);view.setTextColor(ink);
        view.setPadding(dp(16),dp(8),dp(16),dp(8));
        view.setGravity(Gravity.CENTER_VERTICAL);
        view.setMinHeight(dp(54));view.setCompoundDrawablePadding(dp(16));
        column.addView(view,-1,-2);return view;
    }
    void section(String label) {
        if(column.getChildCount()>0) {
            View line=new View(context);line.setBackgroundColor(rule);
            LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,dp(1));
            lp.topMargin=dp(10);column.addView(line,lp);
        }
        TextView header=text(label,16);
        header.setTypeface(Typeface.DEFAULT_BOLD);
        if(android.os.Build.VERSION.SDK_INT>=28)header.setAccessibilityHeading(true);
    }
    private TextView row(CharSequence label,Runnable action) {
        TextView view=text(label,16);
        view.setBackgroundResource(android.R.drawable.list_selector_background);
        view.setFocusable(true);view.setOnClickListener(v->action.run());
        return view;
    }
    void action(int icon,String title,Runnable open) {
        row(title,open).setCompoundDrawablesRelativeWithIntrinsicBounds(icon,0,0,0);
    }
    void repositories(String title,List<String> names,Consumer<String> open,boolean showEmpty) {
        if(names.isEmpty() && !showEmpty)return;
        section(title);
        if(names.isEmpty()) {
            TextView hint=text("在仓库概览中点「置顶」，就能从这里快速打开。",14);
            hint.setTextColor(muted);
        }
        for(String name:names) {
            int slash=name.indexOf('/');
            SpannableString label=new SpannableString(name.replaceFirst("/","\n"));
            if(slash>0) {
                label.setSpan(new ForegroundColorSpan(muted),0,slash,Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
                label.setSpan(new RelativeSizeSpan(.82f),0,slash,Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
            }
            TextView repo=row(label,()->open.accept(name));
            repo.setContentDescription(name);repo.setTag("home-repo:"+name);
            IdentityIcon.attach(repo,name,true);
            repo.setCompoundDrawablePadding(dp(16));repo.setMinHeight(dp(64));
        }
    }
}
