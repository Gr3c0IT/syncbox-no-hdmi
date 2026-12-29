package tv.fam.stick;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.media.projection.MediaProjectionManager;
import android.os.Build;
import android.os.Bundle;

/** Schermata trasparente: chiede la cattura ad Android, avvia il servizio e si chiude. */
public final class AutoActivity extends Activity {
    static final String AUTO = "auto";

    static boolean enabled(Context c) { return c.getSharedPreferences("led", MODE_PRIVATE).getBoolean(AUTO, true); }

    static void launch(Context c) {
        // Finché non c'è l'indirizzo della TV non si parte: non si saprebbe a chi inviare.
        if (!enabled(c) || CaptureService.running || !c.getSharedPreferences("led", MODE_PRIVATE).contains("host")) return;
        try {
            c.startActivity(new Intent(c, AutoActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_NO_ANIMATION));
        } catch (RuntimeException e) {
            CaptureService.status = "Avvio automatico non riuscito";
        }
    }

    static void start(Context c, int result, Intent data) {
        Intent i = new Intent(c, CaptureService.class).putExtra(CaptureService.CODE, result).putExtra(CaptureService.DATA, data)
                .putExtra(CaptureService.HOST, c.getSharedPreferences("led", MODE_PRIVATE).getString("host", ""));
        if (Build.VERSION.SDK_INT >= 26) c.startForegroundService(i); else c.startService(i);
    }

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        if (b != null) return;
        try {
            startActivityForResult(((MediaProjectionManager) getSystemService(MEDIA_PROJECTION_SERVICE)).createScreenCaptureIntent(), 1);
        } catch (RuntimeException e) {
            finish();
        }
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        if (result == RESULT_OK && data != null) start(this, result, data);
        else CaptureService.status = "Permesso di cattura non concesso";
        finish();
        overridePendingTransition(0, 0);
    }
}
