package tv.fam.tcl;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.Locale;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * Gamma delle scene scure. Il valore sta nella box ("Scene scure" nella sua pagina) e tvambi lo rilegge ogni 5 s:
 * l'app cambia quello, senza una seconda curva che si sommerebbe. Più basso = ombre più chiare.
 */
final class Shadows {
    static final int MIN = 30, MAX = 100; /* centesimi, come i limiti della box */

    private Shadows() { }

    /** Legge il valore attuale prima di cambiarlo, perché può averlo cambiato un profilo o la pagina della box. by in centesimi, 0 = legge soltanto. */
    static int change(String box, int by) throws IOException {
        int now = parse(http("GET", box + "/tv.json")), next = Math.max(MIN, Math.min(MAX, now + by));
        if (next != now) http("POST", box + "/number/TV%3A%20shadow%20curve/set?value=" + String.format(Locale.ROOT, "%.2f", next / 100.0));
        return next;
    }

    static int parse(String json) throws IOException {
        Matcher m = Pattern.compile("\"gamma\"\\s*:\\s*([0-9.]{1,8})\\s*[,}]").matcher(json);
        try {
            if (m.find()) return (int) Math.round(Double.parseDouble(m.group(1)) * 100.0);
        } catch (NumberFormatException ignored) { }
        throw new IOException("gamma mancante");
    }

    private static String http(String method, String url) throws IOException {
        HttpURLConnection c = (HttpURLConnection) new URL(url).openConnection();
        try {
            c.setConnectTimeout(3000);
            c.setReadTimeout(3000);
            c.setRequestMethod(method);
            if (method.equals("POST")) {
                c.setDoOutput(true);
                c.setFixedLengthStreamingMode(0);
                c.getOutputStream().close();
            }
            if (c.getResponseCode() != 200) throw new IOException("risposta " + c.getResponseCode());
            try (InputStream i = c.getInputStream()) {
                ByteArrayOutputStream o = new ByteArrayOutputStream();
                byte[] b = new byte[1024];
                for (int n; o.size() < 8192 && (n = i.read(b)) > 0; ) o.write(b, 0, n);
                return o.toString("UTF-8");
            }
        } finally {
            c.disconnect();
        }
    }
}
