package tv.fam.stick;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;

/** Riavvia i colori dopo l'accensione della Fire Stick o un aggiornamento dell'app. */
public final class AutoReceiver extends BroadcastReceiver {
    @Override public void onReceive(Context c, Intent i) {
        String a = i.getAction();
        if (Intent.ACTION_BOOT_COMPLETED.equals(a) || Intent.ACTION_MY_PACKAGE_REPLACED.equals(a)) AutoActivity.launch(c);
    }
}
