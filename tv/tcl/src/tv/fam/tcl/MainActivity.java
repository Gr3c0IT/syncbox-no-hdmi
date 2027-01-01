package tv.fam.tcl;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.os.Handler;
import android.text.InputType;
import android.view.Gravity;
import android.view.KeyEvent;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.io.IOException;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/** Una schermata: stato, indirizzo della box e pulsante avvia o ferma. La scelta vale anche dopo un riavvio. */
public final class MainActivity extends Activity {
    private final Handler handler = new Handler();
    private Button button;
    private EditText box;
    private TextView state;
    private TextView gamma;
    private ExecutorService net;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        l.setGravity(Gravity.CENTER);
        l.addView(text("Colori LED TV", 34));
        state = text("", 20);
        l.addView(state);
        l.addView(text("Indirizzo IP della box (vuoto = la cerca da sola)", 16));
        box = new EditText(this);
        box.setSingleLine(true);
        box.setInputType(InputType.TYPE_CLASS_PHONE);
        box.setGravity(Gravity.CENTER);
        box.setTextSize(20);
        box.setText(KeeperService.prefs(this).getString(KeeperService.FIXED, ""));
        // Il campo di testo si tiene la freccia giù: con il telecomando non si arriverebbe al pulsante.
        box.setOnKeyListener((v, key, e) -> key == KeyEvent.KEYCODE_DPAD_DOWN
                && (e.getAction() != KeyEvent.ACTION_DOWN || button.requestFocus()));
        button = new Button(this);
        button.setTextSize(22);
        int w = (int) (200 * getResources().getDisplayMetrics().density);
        l.addView(box, new LinearLayout.LayoutParams(w * 3 / 2, LinearLayout.LayoutParams.WRAP_CONTENT));
        l.addView(button, new LinearLayout.LayoutParams(w, LinearLayout.LayoutParams.WRAP_CONTENT));
        LinearLayout row = new LinearLayout(this);
        row.setGravity(Gravity.CENTER);
        gamma = text("Gamma scene scure: ...", 18);
        row.addView(step("Più scure", 5));
        row.addView(gamma, new LinearLayout.LayoutParams(w * 3 / 2, LinearLayout.LayoutParams.WRAP_CONTENT));
        row.addView(step("Più chiare", -5));
        l.addView(row);
        l.addView(text("Parte da solo quando la TV si riavvia. Serve il Debug USB acceso.", 14));
        setContentView(l);
        button.requestFocus();
        button.setOnClickListener(v -> {
            boolean on = !KeeperService.running;
            String a = box.getText().toString().trim();
            if (on && !a.isEmpty() && !a.matches("(\\d{1,3}\\.){3}\\d{1,3}")) {
                KeeperService.status = "Indirizzo della box non valido";
                return;
            }
            KeeperService.prefs(this).edit().putBoolean("on", on).putString(KeeperService.FIXED, a).apply();
            if (on) KeeperService.start(this); else stopService(new Intent(this, KeeperService.class));
        });
        if (b == null && KeeperService.enabled(this)) KeeperService.start(this);
    }

    private Button step(String label, int by) {
        Button b = new Button(this);
        b.setText(label);
        b.setOnClickListener(v -> shade(by));
        return b;
    }

    /** by in centesimi; 0 = legge soltanto. La rete sta fuori dalla schermata, un comando alla volta. */
    private void shade(int by) {
        net.execute(() -> {
            String s;
            try {
                String a = KeeperService.box(this);
                if (a == null) throw new IOException("box non trovata");
                s = String.format(Locale.ITALY, "Gamma scene scure: %.2f", Shadows.change("http://" + a, by) / 100.0);
            } catch (IOException e) {
                s = "Gamma scene scure: la box non risponde";
            }
            String shown = s;
            handler.post(() -> gamma.setText(shown));
        });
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
        box.setEnabled(!KeeperService.running);
        handler.postDelayed(this::refresh, 500);
    }

    @Override protected void onResume() { super.onResume(); net = Executors.newSingleThreadExecutor(); refresh(); shade(0); }

    @Override protected void onPause() { net.shutdown(); handler.removeCallbacksAndMessages(null); super.onPause(); }
}
