package tv.fam.tcl;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.os.IBinder;
import android.util.Base64;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.Inet4Address;
import java.net.InetAddress;
import java.security.KeyFactory;
import java.security.KeyPair;
import java.security.KeyPairGenerator;
import java.security.MessageDigest;
import java.security.spec.PKCS8EncodedKeySpec;
import java.security.spec.X509EncodedKeySpec;

/** Tiene acceso tvambi: lo copia, lo avvia e lo rilancia se si ferma o se la box cambia indirizzo. */
public final class KeeperService extends Service {
    static final String BOX = "hdmi-syncbox.local";
    static final String FIXED = "fisso"; /* solo un IPv4 già controllato: finisce in un comando */
    private static final int CHECK_MS = 15000;
    private static final String DIR = "/data/local/tmp/";
    private static final String OPTIONS = " --map zone-map.json --map-box --gamma 0.5 --bridge-port 5569 --bars --fx-src 11";

    static volatile String status = "Fermo";
    static volatile boolean running;
    private Thread thread;

    static SharedPreferences prefs(Context c) { return c.getSharedPreferences("led", MODE_PRIVATE); }

    static boolean enabled(Context c) { return prefs(c).getBoolean("on", true); }

    static void start(Context c) { c.startForegroundService(new Intent(c, KeeperService.class)); }

    @Override public IBinder onBind(Intent i) { return null; }

    @Override public int onStartCommand(Intent i, int flags, int id) {
        startForeground(1, notification());
        if (thread == null) {
            running = true;
            thread = new Thread(this::keep, "colori-led");
            thread.start();
        }
        return START_STICKY;
    }

    @Override public void onDestroy() {
        running = false;
        if (thread != null) thread.interrupt();
        super.onDestroy();
    }

    private void keep() {
        Adb adb = null;
        boolean copied = false;
        while (running) {
            try {
                if (adb == null) {
                    status = "Collegamento alla TV...";
                    adb = new Adb(5555, key(), () -> status = "Accetta il debug sulla TV e scegli \"Consenti sempre\"");
                    copied = false;
                }
                if (!copied) { copy(adb, "tvambi", true); copy(adb, "zone-map.json", false); copied = true; }
                String box = box(this);
                if (box == null) status = "Box non trovata sulla rete: premi Ferma e scrivi il suo indirizzo";
                else check(adb, box);
            } catch (Exception e) {
                if (adb != null) adb.close();
                adb = null;
                status = e instanceof java.net.ConnectException ? "Debug USB spento sulla TV" : "Riprovo: " + e.getMessage();
            }
            try { Thread.sleep(CHECK_MS); } catch (InterruptedException e) { break; }
        }
        // Fermato dall'utente: si ferma anche il programma.
        try {
            if (adb != null) adb.shell("kill $(pidof tvambi)");
        } catch (IOException ignored) {
        } finally {
            if (adb != null) adb.close();
        }
        status = "Fermo";
    }

    private static void check(Adb adb, String box) throws IOException, InterruptedException {
        String line = adb.shell("p=$(pidof tvambi) && tr '\\0' ' ' < /proc/${p%% *}/cmdline").trim();
        if (line.contains("--host " + box + " ")) { status = "Attivo verso la box " + box; return; }
        if (line.contains("--host ")) { adb.shell("kill $(pidof tvambi)"); Thread.sleep(1500); }
        // Senza terminale: con "shell:" la sua chiusura può fermare il programma prima che nohup sia attivo.
        String pid = adb.exec("cd " + DIR + "; LD_LIBRARY_PATH=/vendor/lib:/system/lib setsid nohup ./tvambi --host " + box + OPTIONS
                + " </dev/null >tvambi.log 2>&1 & sleep 2; pidof tvambi").trim();
        status = pid.isEmpty() ? "Il programma non parte, riprovo" : "Avviato verso la box " + box;
    }

    /** Copia il file solo se è diverso; prima un file temporaneo, così non resta mai a metà. */
    private void copy(Adb adb, String name, boolean program) throws Exception {
        byte[] b = asset(name);
        StringBuilder sum = new StringBuilder();
        for (byte x : MessageDigest.getInstance("SHA-256").digest(b)) sum.append(String.format("%02x", x));
        String f = DIR + name;
        if (adb.shell("sha256sum " + f + " 2>/dev/null").startsWith(sum.toString())) return;
        adb.feed("cat > " + f + ".new", b);
        for (int i = 0; !adb.shell("sha256sum " + f + ".new").startsWith(sum.toString()); i++) {
            if (i == 20) throw new IOException("copia non riuscita");
            Thread.sleep(100);
        }
        if (program) adb.shell("kill $(pidof tvambi) 2>/dev/null; chmod 755 " + f + ".new");
        adb.shell("mv -f " + f + ".new " + f);
        if (program) Thread.sleep(1000);
    }

    private byte[] asset(String name) throws IOException {
        try (InputStream i = getAssets().open(name)) {
            ByteArrayOutputStream o = new ByteArrayOutputStream();
            byte[] b = new byte[16384];
            for (int n; (n = i.read(b)) > 0; ) o.write(b, 0, n);
            return o.toByteArray();
        }
    }

    /** Indirizzo della box: quello scritto dall'utente, altrimenti il nome in rete, altrimenti l'ultimo che ha funzionato. */
    static String box(Context c) {
        SharedPreferences p = prefs(c);
        String fixed = p.getString(FIXED, "");
        if (!fixed.isEmpty()) return fixed;
        try {
            for (InetAddress a : InetAddress.getAllByName(BOX))
                if (a instanceof Inet4Address) {
                    p.edit().putString("box", a.getHostAddress()).apply();
                    return a.getHostAddress();
                }
        } catch (IOException ignored) { }
        return p.getString("box", null);
    }

    /** Chiave di questa app per l'ADB della TV: creata al primo avvio, resta nei suoi dati privati. */
    private KeyPair key() throws Exception {
        SharedPreferences p = prefs(this);
        String priv = p.getString("priv", null), pub = p.getString("pub", null);
        KeyFactory f = KeyFactory.getInstance("RSA");
        if (priv != null && pub != null)
            return new KeyPair(f.generatePublic(new X509EncodedKeySpec(Base64.decode(pub, 0))),
                    f.generatePrivate(new PKCS8EncodedKeySpec(Base64.decode(priv, 0))));
        KeyPairGenerator g = KeyPairGenerator.getInstance("RSA");
        g.initialize(2048);
        KeyPair k = g.generateKeyPair();
        p.edit().putString("priv", Base64.encodeToString(k.getPrivate().getEncoded(), 0))
                .putString("pub", Base64.encodeToString(k.getPublic().getEncoded(), 0)).commit();
        return k;
    }

    private Notification notification() {
        getSystemService(NotificationManager.class).createNotificationChannel(
                new NotificationChannel("led", "Colori LED", NotificationManager.IMPORTANCE_LOW));
        return new Notification.Builder(this, "led").setSmallIcon(android.R.drawable.ic_menu_view).setContentTitle("Colori LED attivi")
                .setContentIntent(PendingIntent.getActivity(this, 0, new Intent(this, MainActivity.class), PendingIntent.FLAG_IMMUTABLE))
                .setOngoing(true).build();
    }
}
