package tv.fam.stick;

import android.app.Activity;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.graphics.PixelFormat;
import android.hardware.display.DisplayManager;
import android.hardware.display.VirtualDisplay;
import android.media.Image;
import android.media.ImageReader;
import android.media.projection.MediaProjection;
import android.media.projection.MediaProjectionManager;
import android.os.Build;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.IBinder;
import android.os.SystemClock;
import android.util.Log;

import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;

/** Legge una copia ridotta dello schermo e la manda alla TV. Le app protette restano nere: lo decide Android. */
public final class CaptureService extends Service {
    static final String CODE = "code", DATA = "data", HOST = "host";
    static final int PORT = 5569;
    private static final int W = 128, H = 72, MIN_GAP_MS = 15, REPEAT_MS = 100;

    static volatile boolean running;
    static volatile String status = "Fermo";
    static volatile long sent, frames;
    static volatile float[] gains = Grid.gains(1);

    /** Scene scure rispetto alla TV, in passi da 0,1: positivo = più chiare. 0 = come la TV. */
    static final String SHADOWS = "ombre";
    static final int MAX_SHADOWS = 4;

    static int shadows(Context c) {
        return Math.max(-MAX_SHADOWS, Math.min(MAX_SHADOWS, c.getSharedPreferences("led", MODE_PRIVATE).getInt(SHADOWS, 0)));
    }

    static void useShadows(int steps) { gains = Grid.gains(1 - steps / 10f); }

    private HandlerThread thread;
    private Handler handler;
    private MediaProjection projection;
    private VirtualDisplay display;
    private ImageReader reader;
    private DatagramSocket socket;
    private InetAddress host;
    private final byte[] packet = Grid.newPacket();
    private final Bars bars = new Bars();
    private int counter, loggedV, loggedH;
    private long lastSend;
    private boolean haveFrame;

    /** Con lo schermo fermo Android non manda immagini nuove: si ripete l'ultima, o la striscia si spegne. */
    private void repeat() {
        if (haveFrame && SystemClock.elapsedRealtime() - lastSend >= REPEAT_MS) send();
        handler.postDelayed(this::repeat, REPEAT_MS);
    }

    private static final class Stopped extends MediaProjection.Callback {
        private final Service service;
        Stopped(Service service) { this.service = service; }
        @Override public void onStop() { service.stopSelf(); }
    }

    @Override public IBinder onBind(Intent i) { return null; }

    @Override public int onStartCommand(Intent i, int flags, int id) {
        if (i == null || running) return START_NOT_STICKY;
        startForeground(1, notification());
        final int code = i.getIntExtra(CODE, Activity.RESULT_CANCELED);
        final Intent data = i.getParcelableExtra(DATA);
        final String address = i.getStringExtra(HOST);
        running = true;
        sent = frames = 0;
        useShadows(shadows(this));
        status = "Avvio...";
        thread = new HandlerThread("cattura");
        thread.start();
        handler = new Handler(thread.getLooper());
        handler.post(() -> begin(code, data, address));
        return START_NOT_STICKY;
    }

    private void begin(int code, Intent data, String address) {
        try {
            host = InetAddress.getByName(address);
            MediaProjectionManager m = (MediaProjectionManager) getSystemService(Context.MEDIA_PROJECTION_SERVICE);
            projection = m.getMediaProjection(code, data);
            projection.registerCallback(new Stopped(this), handler);
            reader = ImageReader.newInstance(W, H, PixelFormat.RGBA_8888, 3);
            reader.setOnImageAvailableListener(this::frame, handler);
            display = projection.createVirtualDisplay("colori-led", W, H, 160,
                    DisplayManager.VIRTUAL_DISPLAY_FLAG_AUTO_MIRROR, reader.getSurface(), null, handler);
            status = "Attivo verso " + address;
            handler.postDelayed(this::repeat, REPEAT_MS);
        } catch (Exception e) {
            status = "Errore: " + e.getMessage();
            stopSelf();
        }
    }

    private void frame(ImageReader r) {
        Image image = r.acquireLatestImage();
        if (image == null) return;
        try {
            Image.Plane p = image.getPlanes()[0];
            bars.track(p.getBuffer(), W, H, p.getPixelStride(), p.getRowStride(), SystemClock.elapsedRealtime());
            if (bars.cutV() != loggedV || bars.cutH() != loggedH) {
                loggedV = bars.cutV();
                loggedH = bars.cutH();
                Log.i("ColoriLED", "bande nere: " + loggedV + " righe su " + H + " sopra e sotto, " + loggedH + " colonne su " + W + " ai lati");
            }
            Grid.fill(p.getBuffer(), W, H, p.getPixelStride(), p.getRowStride(), bars.cutH(), bars.cutV(), counter++, gains, packet);
            haveFrame = true;
            frames++;
        } finally {
            image.close();
        }
        if (SystemClock.elapsedRealtime() - lastSend >= MIN_GAP_MS) send();
    }

    private void send() {
        lastSend = SystemClock.elapsedRealtime();
        try {
            if (socket == null) socket = new DatagramSocket();
            socket.send(new DatagramPacket(packet, packet.length, host, PORT));
            sent++;
        } catch (Exception e) {
            // Un socket aperto prima che il Wi-Fi sia pronto (all'accensione) non funziona più: va rifatto.
            if (socket != null) socket.close();
            socket = null;
            status = "Rete non disponibile, riprovo";
            return;
        }
        if (status.startsWith("Rete")) status = "Attivo verso " + host.getHostAddress();
    }

    @Override public void onDestroy() {
        running = false;
        if (!status.startsWith("Errore")) status = "Fermo";
        if (handler != null) {
            handler.removeCallbacksAndMessages(null);
            handler.post(() -> {
                if (display != null) display.release();
                if (reader != null) reader.close();
                if (projection != null) projection.stop();
                if (socket != null) socket.close();
                thread.quitSafely();
            });
        }
        super.onDestroy();
    }

    private Notification notification() {
        Notification.Builder b;
        if (Build.VERSION.SDK_INT >= 26) {
            NotificationManager n = (NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE);
            n.createNotificationChannel(new NotificationChannel("led", "Colori LED", NotificationManager.IMPORTANCE_LOW));
            b = new Notification.Builder(this, "led");
        } else {
            b = new Notification.Builder(this);
        }
        PendingIntent open = PendingIntent.getActivity(this, 0, new Intent(this, MainActivity.class),
                Build.VERSION.SDK_INT >= 23 ? PendingIntent.FLAG_IMMUTABLE : 0);
        return b.setSmallIcon(android.R.drawable.ic_menu_view).setContentTitle("Colori LED attivi")
                .setContentIntent(open).setOngoing(true).build();
    }
}
