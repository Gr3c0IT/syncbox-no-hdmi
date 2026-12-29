package tv.fam.tcl;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;

/** Accensione della TV o aggiornamento dell'app. */
public final class BootReceiver extends BroadcastReceiver {
    @Override public void onReceive(Context c, Intent i) {
        String a = i.getAction();
        if ((Intent.ACTION_BOOT_COMPLETED.equals(a) || Intent.ACTION_MY_PACKAGE_REPLACED.equals(a)) && KeeperService.enabled(c))
            KeeperService.start(c);
    }
}
