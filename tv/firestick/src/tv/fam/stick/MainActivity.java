package tv.fam.stick;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.media.projection.MediaProjectionManager;
import android.os.Bundle;
import android.os.Handler;
import android.text.InputType;
import android.view.Gravity;
import android.view.KeyEvent;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.TextView;

/** Una schermata: indirizzo della TV, avvia o ferma, stato. */
public final class MainActivity extends Activity {
    private EditText host;
    private Button button;
    private TextView state, shadows;
    private SharedPreferences prefs;
    private final Handler handler = new Handler();

    private void refresh() {
        boolean on = CaptureService.running;
        button.setText(on ? "Ferma" : "Avvia");
        host.setEnabled(!on);
        state.setText(CaptureService.status + (on ? "\nImmagini lette: " + CaptureService.frames
                + "   Inviate: " + CaptureService.sent : ""));
        handler.postDelayed(this::refresh, 500);
    }

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        prefs = getSharedPreferences("led", MODE_PRIVATE);
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        l.setGravity(Gravity.CENTER);
        int p = (int) (48 * getResources().getDisplayMetrics().density);
        l.setPadding(p, p, p, p);
        l.addView(text("Colori LED", 34));
        l.addView(text("Indirizzo IP della TV", 18));
        host = new EditText(this);
        host.setSingleLine(true);
        host.setInputType(InputType.TYPE_CLASS_PHONE);
        host.setGravity(Gravity.CENTER);
        host.setTextSize(24);
        host.setHint("per esempio 192.168.1.50");
        host.setText(prefs.getString("host", ""));
        // Il campo di testo si tiene la freccia giù: con il telecomando non si arriverebbe al pulsante.
        host.setOnKeyListener((v, key, e) -> key == KeyEvent.KEYCODE_DPAD_DOWN
                && (e.getAction() != KeyEvent.ACTION_DOWN || button.requestFocus()));
        l.addView(host, new LinearLayout.LayoutParams(p * 6, LinearLayout.LayoutParams.WRAP_CONTENT));
        button = new Button(this);
        button.setTextSize(22);
        l.addView(button, new LinearLayout.LayoutParams(p * 4, LinearLayout.LayoutParams.WRAP_CONTENT));
        state = text("", 18);
        l.addView(state);
        LinearLayout row = new LinearLayout(this);
        row.setGravity(Gravity.CENTER);
        shadows = text("", 18);
        row.addView(step("Più scure", -1));
        row.addView(shadows, new LinearLayout.LayoutParams(p * 6, LinearLayout.LayoutParams.WRAP_CONTENT));
        row.addView(step("Più chiare", 1));
        l.addView(row);
        shade(0);
        CheckBox auto = new CheckBox(this);
        auto.setText("Avvia da solo all'accensione");
        auto.setTextSize(18);
        auto.setChecked(AutoActivity.enabled(this));
        auto.setOnCheckedChangeListener((v, on) -> prefs.edit().putBoolean(AutoActivity.AUTO, on).apply());
        l.addView(auto, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT));
        l.addView(text("Le app protette, come Netflix, restano nere.", 14));
        setContentView(l);
        if (host.length() == 0) host.requestFocus(); else button.requestFocus();
        button.setOnClickListener(v -> toggle());
    }

    private Button step(String label, int by) {
        Button b = new Button(this);
        b.setText(label);
        b.setOnClickListener(v -> shade(by));
        return b;
    }

    /** Vale subito, anche mentre la cattura è attiva. */
    private void shade(int by) {
        int max = CaptureService.MAX_SHADOWS, n = Math.max(-max, Math.min(max, CaptureService.shadows(this) + by));
        if (by != 0) prefs.edit().putInt(CaptureService.SHADOWS, n).apply();
        CaptureService.useShadows(n);
        shadows.setText("Gamma scene scure: " + (n == 0 ? "come la TV" : (n > 0 ? "+" : "") + n));
    }

    private TextView text(String s, int size) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(size);
        t.setGravity(Gravity.CENTER);
        t.setPadding(0, size / 2, 0, size / 2);
        return t;
    }

    private void toggle() {
        if (CaptureService.running) {
            stopService(new Intent(this, CaptureService.class));
            return;
        }
        String a = host.getText().toString().trim();
        if (!a.matches("\\d{1,3}(\\.\\d{1,3}){3}")) {
            CaptureService.status = "Scrivi l'indirizzo IP della TV";
            return;
        }
        prefs.edit().putString("host", a).apply();
        MediaProjectionManager m = (MediaProjectionManager) getSystemService(Context.MEDIA_PROJECTION_SERVICE);
        try {
            startActivityForResult(m.createScreenCaptureIntent(), 1);
        } catch (RuntimeException e) {
            CaptureService.status = "Questa Fire Stick non permette la cattura dello schermo";
        }
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        if (request != 1) return;
        if (result != RESULT_OK || data == null) {
            CaptureService.status = "Permesso di cattura non concesso";
            return;
        }
        AutoActivity.start(this, result, data);
    }

    @Override protected void onResume() { super.onResume(); refresh(); }

    @Override protected void onPause() { handler.removeCallbacksAndMessages(null); super.onPause(); }
}
