package team.ht8.mygithub;

import android.content.Context;
import android.graphics.*;
import android.text.*;
import android.text.style.BackgroundColorSpan;
import android.widget.TextView;
import java.util.Arrays;

// Draw a gutter only for visible logical line starts. Soft wraps and clipboard
// selection use the unchanged source string.
final class SourceView extends TextView {
    private final Paint numbers=new Paint(Paint.ANTI_ALIAS_FLAG);
    private final BackgroundColorSpan hit=new BackgroundColorSpan(0x77e89818);
    private int[] starts;
    private String previous="";
    private int from;
    SourceView(Context context,int ink,int muted) {
        super(context);
        setTextSize(14);setTextColor(ink);setTextIsSelectable(true);
        numbers.setTypeface(Typeface.MONOSPACE);
        numbers.setTextSize(getTextSize()*0.85f);
        numbers.setColor(muted);
        numbers.setTextAlign(Paint.Align.RIGHT);
        setTextDirection(TEXT_DIRECTION_LTR);
        display("",false);
    }
    void display(CharSequence text,boolean source) {
        int pad=Math.round(getResources().getDisplayMetrics().density*10);
        previous="";from=0;
        starts=null;
        if(source) {
            int count=1;
            for(int i=0;i<text.length();i++)if(text.charAt(i)=='\n')count++;
            starts=new int[count];
            for(int i=0,j=1;i<text.length();i++)if(text.charAt(i)=='\n')starts[j++]=i+1;
        }
        setTypeface(source?Typeface.MONOSPACE:Typeface.DEFAULT);
        int gutter=source?(int)numbers.measureText(" "+starts.length+" "):0;
        setPadding(pad+gutter,pad,pad,pad);
        setText(text,BufferType.SPANNABLE);
    }
    int locate(String term,boolean line) {
        Spannable text=(Spannable)getText();
        text.removeSpan(hit);
        if(term.isEmpty())return -1;
        int offset,end;
        if(line) {
            int index;
            try {index=Integer.parseInt(term)-1;}catch(NumberFormatException e){return -1;}
            if(starts==null || index<0 || index>=starts.length)return -1;
            offset=starts[index];end=index+1<starts.length?starts[index+1]:text.length();
            previous="";from=offset;
        } else {
            String body=text.toString();
            offset=body.indexOf(term,previous.equals(term)?from:0);
            if(offset<0)offset=body.indexOf(term);
            if(offset<0)return -1;
            previous=term;from=end=offset+term.length();
        }
        if(end>offset)text.setSpan(hit,offset,end,Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        return offset;
    }
    @Override protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        Layout layout=getLayout();
        if(starts==null || layout==null)return;
        Rect bounds=canvas.getClipBounds();
        int first=layout.getLineForVertical(bounds.top-getTotalPaddingTop());
        int last=layout.getLineForVertical(bounds.bottom-getTotalPaddingTop());
        for(int i=first;i<=last;i++) {
            int at=Arrays.binarySearch(starts,layout.getLineStart(i));
            if(at>=0)canvas.drawText(Integer.toString(at+1),getPaddingLeft()-numbers.measureText(" "),
                getTotalPaddingTop()+layout.getLineBaseline(i),numbers);
        }
    }
}
