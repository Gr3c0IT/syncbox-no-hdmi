package tv.fam.tcl;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.os.Handler;
import android.view.Gravity;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;

/** Una schermata: stato e pulsante avvia o ferma. La scelta vale anche dopo un riavvio. */
public final class MainActivity extends Activity {
    private final Handler handler = new Handler();
    private Button button;
    private TextView state;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        l.setGravity(Gravity.CENTER);
        l.addView(text("Colori LED TV", 34));
        state = text("", 20);
        l.addView(state);
        button = new Button(this);
        button.setTextSize(22);
        int w = (int) (200 * getResources().getDisplayMetrics().density);
        l.addView(button, new LinearLayout.LayoutParams(w, LinearLayout.LayoutParams.WRAP_CONTENT));
        l.addView(text("Parte da solo quando la TV si riavvia. Serve il Debug USB acceso.", 14));
        setContentView(l);
        button.requestFocus();
        button.setOnClickListener(v -> {
            boolean on = !KeeperService.running;
            KeeperService.prefs(this).edit().putBoolean("on", on).apply();
            if (on) KeeperService.start(this); else stopService(new Intent(this, KeeperService.class));
        });
        if (b == null && KeeperService.enabled(this)) KeeperService.start(this);
    }

    private TextView text(String s, int size) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(size);
        t.setGravity(Gravity.CENTER);
        t.setPadding(24, size, 24, size);
        return t;
    }

    private void refresh() {
        state.setText(KeeperService.status);
        button.setText(KeeperService.running ? "Ferma" : "Avvia");
        handler.postDelayed(this::refresh, 500);
    }

    @Override protected void onResume() { super.onResume(); refresh(); }

    @Override protected void onPause() { handler.removeCallbacksAndMessages(null); super.onPause(); }
}
