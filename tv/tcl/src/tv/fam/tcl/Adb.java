package tv.fam.tcl;

import java.io.Closeable;
import java.io.DataInputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.math.BigInteger;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.security.KeyPair;
import java.security.Signature;
import java.security.interfaces.RSAPublicKey;
import java.util.Base64;

/** Client ADB minimo: si collega solo all'ADB di questa stessa TV ed esegue comandi della shell. */
final class Adb implements Closeable {
    private static final int CNXN = 0x4e584e43, AUTH = 0x48545541, OPEN = 0x4e45504f, OKAY = 0x59414b4f, WRTE = 0x45545257, CLSE = 0x45534c43;
    private static final int LIMIT = 1 << 20;
    /** Intestazione PKCS#1 per SHA-1: il codice casuale di ADB viene firmato come se fosse già un SHA-1. */
    private static final byte[] SHA1 = {0x30, 0x21, 0x30, 0x09, 0x06, 0x05, 0x2b, 0x0e, 0x03, 0x02, 0x1a, 0x05, 0x00, 0x04, 0x14};

    interface Waiting { void onUserPrompt(); }

    private final Socket socket = new Socket();
    private final DataInputStream in;
    private final OutputStream out;
    private int maxData, nextId = 1;
    private int cmd, arg0, arg1;
    private byte[] data;

    Adb(int port, KeyPair key, Waiting waiting) throws Exception {
        try {
            socket.connect(new InetSocketAddress("127.0.0.1", port), 3000);
            socket.setSoTimeout(10000);
            socket.setTcpNoDelay(true);
            in = new DataInputStream(socket.getInputStream());
            out = socket.getOutputStream();
            send(CNXN, 0x01000001, LIMIT, "host::\0".getBytes(StandardCharsets.US_ASCII));
            boolean signed = false, offered = false;
            while (true) {
                read();
                if (cmd == CNXN) break;
                if (cmd != AUTH || arg0 != 1 || data.length != 20) throw new IOException("risposta ADB inattesa");
                if (!signed) {
                    signed = true;
                    Signature s = Signature.getInstance("NONEwithRSA");
                    s.initSign(key.getPrivate());
                    s.update(SHA1);
                    s.update(data);
                    send(AUTH, 2, 0, s.sign());
                } else if (!offered) {
                    // Chiave non ancora autorizzata: la TV mostra la finestra e si aspetta la risposta.
                    offered = true;
                    waiting.onUserPrompt();
                    socket.setSoTimeout(180000);
                    send(AUTH, 3, 0, (encode((RSAPublicKey) key.getPublic()) + " colori-led@tv\0").getBytes(StandardCharsets.US_ASCII));
                } else {
                    throw new IOException("autorizzazione rifiutata");
                }
            }
            socket.setSoTimeout(15000);
            maxData = Math.min(arg1, LIMIT);
            if (maxData < 1) throw new IOException("risposta ADB inattesa");
        } catch (Exception e) {
            close();
            throw e;
        }
    }

    String shell(String command) throws IOException { return run("shell:" + command, null); }

    /** Come shell, ma senza terminale. */
    String exec(String command) throws IOException { return run("exec:" + command, null); }

    /** Esegue il comando passandogli `input` come standard input. */
    void feed(String command, byte[] input) throws IOException { run("exec:" + command, input); }

    private String run(String service, byte[] input) throws IOException {
        int id = nextId++, remote = 0, sent = 0;
        send(OPEN, id, 0, (service + "\0").getBytes(StandardCharsets.UTF_8));
        StringBuilder text = new StringBuilder();
        while (true) {
            read();
            if (arg1 != id) continue; // resto di un comando precedente
            if (cmd == OKAY) {
                remote = arg0;
                if (input != null) {
                    int n = Math.min(maxData, input.length - sent);
                    if (n == 0) { send(CLSE, id, remote, new byte[0]); return text.toString(); }
                    byte[] part = new byte[n];
                    System.arraycopy(input, sent, part, 0, n);
                    sent += n;
                    send(WRTE, id, remote, part);
                }
            } else if (cmd == WRTE) {
                if (text.length() < 65536) text.append(new String(data, StandardCharsets.UTF_8));
                send(OKAY, id, arg0, new byte[0]);
            } else if (cmd == CLSE) {
                if (remote == 0) throw new IOException("comando rifiutato");
                send(CLSE, id, remote, new byte[0]);
                return text.toString();
            }
        }
    }

    private void send(int c, int a, int b, byte[] d) throws IOException {
        int sum = 0;
        for (byte x : d) sum += x & 255;
        ByteBuffer m = ByteBuffer.allocate(24 + d.length).order(ByteOrder.LITTLE_ENDIAN);
        m.putInt(c).putInt(a).putInt(b).putInt(d.length).putInt(sum).putInt(~c).put(d);
        out.write(m.array());
        out.flush();
    }

    private void read() throws IOException {
        byte[] h = new byte[24];
        in.readFully(h);
        ByteBuffer m = ByteBuffer.wrap(h).order(ByteOrder.LITTLE_ENDIAN);
        cmd = m.getInt();
        arg0 = m.getInt();
        arg1 = m.getInt();
        int n = m.getInt();
        m.getInt();
        if (m.getInt() != ~cmd || n < 0 || n > LIMIT) throw new IOException("messaggio ADB non valido");
        data = new byte[n];
        in.readFully(data);
    }

    /** Chiave pubblica nel formato di Android: parole, n0inv, modulo e R^2 in little endian, esponente. */
    static String encode(RSAPublicKey k) {
        BigInteger n = k.getModulus(), word = BigInteger.ONE.shiftLeft(32);
        ByteBuffer b = ByteBuffer.allocate(524).order(ByteOrder.LITTLE_ENDIAN);
        b.putInt(64).putInt(n.mod(word).modInverse(word).negate().mod(word).intValue());
        little(b, n);
        little(b, BigInteger.ONE.shiftLeft(4096).mod(n));
        b.putInt(k.getPublicExponent().intValue());
        return Base64.getEncoder().encodeToString(b.array());
    }

    private static void little(ByteBuffer b, BigInteger v) {
        for (int i = 0; i < 256; i++, v = v.shiftRight(8)) b.put(v.byteValue());
    }

    @Override public void close() {
        try { socket.close(); } catch (IOException ignored) { }
    }
}
