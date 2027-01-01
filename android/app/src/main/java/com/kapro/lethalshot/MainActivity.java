package com.kapro.lethalshot;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;
import android.os.Build;
import android.os.Bundle;
import android.view.Gravity;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileWriter;
import java.io.IOException;
import java.io.OutputStream;
import java.io.OutputStreamWriter;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

/**
 * Shell minimo do bring-up: abre, deixa escolher a pasta do jogo
 * (copia do proprio usuario) e mostra o log na tela. O boot do
 * runtime recompilado entra nas proximas iteracoes; nada aqui finge
 * que o jogo ja roda.
 */
public class MainActivity extends Activity {
    private static final int REQUEST_FOLDER = 1001;
    private static final int REQUEST_XISO = 1002;
    private static final int REQUEST_SAVE_LOG = 1003;
    private static final String VERSION = "0.10-partition0";
    private static final String PREFS = "lethalshot";
    private static final String KEY_FOLDER = "game_folder_uri";
    private static final String KEY_XISO = "game_xiso_uri";
    private static final String KEY_BOOTING = "boot_in_progress";

    static {
        System.loadLibrary("main");
    }

    private TextView logView;
    private Button bootButton;
    private Uri acceptedXiso;
    private boolean safeMode;
    private ScrollView scrollView;
    private final StringBuilder sessionLog = new StringBuilder();

    private native String nativeStatus();
    private native String nativeBoot(int fd, String dataDir);
    private native String nativeBootLog(String dataDir);

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        int pad = (int) (16 * getResources().getDisplayMetrics().density);
        root.setPadding(pad, pad, pad, pad);

        TextView title = new TextView(this);
        title.setText("Lethal Shot — bring-up");
        title.setTextSize(20);
        title.setGravity(Gravity.CENTER);
        root.addView(title);

        Button chooseXiso = new Button(this);
        chooseXiso.setText("Escolher arquivo .iso/.xiso do jogo");
        chooseXiso.setOnClickListener(v -> chooseXiso());
        root.addView(chooseXiso);

        Button choose = new Button(this);
        choose.setText("Escolher pasta do jogo (extraida)");
        choose.setOnClickListener(v -> chooseFolder());
        root.addView(choose);

        Button saveLog = new Button(this);
        saveLog.setText("Salvar/compartilhar log .txt");
        saveLog.setOnClickListener(v -> saveLog());
        root.addView(saveLog);

        bootButton = new Button(this);
        bootButton.setText("Tentar boot do jogo (manual)");
        bootButton.setEnabled(false);
        bootButton.setOnClickListener(v -> {
            if (acceptedXiso != null) bootFromIso(acceptedXiso);
        });
        root.addView(bootButton);

        logView = new TextView(this);
        logView.setTextSize(13);
        logView.setTypeface(android.graphics.Typeface.MONOSPACE);
        scrollView = new ScrollView(this);
        scrollView.addView(logView);
        root.addView(scrollView, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f));

        setContentView(root);

        log("Lethal Shot bring-up " + VERSION + " (pasta, .iso ou .xiso)");
        log("Aparelho: " + Build.MANUFACTURER + " " + Build.MODEL
                + " | Android " + Build.VERSION.RELEASE
                + " (API " + Build.VERSION.SDK_INT + ")");
        log("ABI: " + String.join(", ", Build.SUPPORTED_ABIS));
        log("Nativo: " + nativeStatus());
        SharedPreferences bootPrefs = getSharedPreferences(PREFS, MODE_PRIVATE);
        safeMode = bootPrefs.getBoolean(KEY_BOOTING, false);
        if (safeMode) {
            bootPrefs.edit().putBoolean(KEY_BOOTING, false).commit();
            log("MODO SEGURO: sessao anterior terminou durante o boot (crash provavel).");
            log("Nenhum boot automatico nesta abertura. Gere o log .txt e envie no chat.");
            log("Para tentar de novo, escolha o ISO e toque em 'Tentar boot do jogo (manual)'.");
        }
        String crash = readCrashLog();
        if (!crash.isEmpty()) {
            log("Crash nativo da sessao anterior:");
            for (String line : crash.split("\n")) log("crash| " + line);
        }
        String previous = nativeBootLog(getFilesDir().getAbsolutePath());
        if (previous != null && !previous.isEmpty()) {
            log("Log do runtime da sessao anterior (boot):");
            for (String line : previous.split("\n")) log("runtime| " + line);
        }

        SharedPreferences prefs = getSharedPreferences(PREFS, MODE_PRIVATE);
        String savedXiso = prefs.getString(KEY_XISO, null);
        String savedFolder = prefs.getString(KEY_FOLDER, null);
        if (savedXiso != null) {
            log("ISO/XISO salvo: " + displayName(Uri.parse(savedXiso)));
            validateXiso(Uri.parse(savedXiso));
        } else if (savedFolder != null) {
            log("Pasta do jogo salva: " + savedFolder);
            log("Proxima etapa: boot do runtime recompilado a partir desta pasta.");
        } else {
            log("Nenhum jogo escolhido ainda.");
            log("Toque em 'Escolher arquivo .iso/.xiso do jogo' e aponte para o Fatal Frame 1 Xbox NTSC-U (.iso ou .xiso), ou escolha a pasta extraida (default.xbe + Media).");
        }
    }

    private void chooseXiso() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        intent.putExtra(Intent.EXTRA_MIME_TYPES,
                new String[]{"application/octet-stream", "application/x-iso9660-image"});
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION
                | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
        startActivityForResult(intent, REQUEST_XISO);
    }

    private void saveLog() {
        String stamp = new SimpleDateFormat("yyyyMMdd-HHmmss", Locale.US).format(new Date());
        Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("text/plain");
        intent.putExtra(Intent.EXTRA_TITLE, "lethal-shot-log-" + stamp + ".txt");
        startActivityForResult(intent, REQUEST_SAVE_LOG);
    }

    private String buildLogExport() {
        String generated = new SimpleDateFormat("yyyy-MM-dd HH:mm:ss", Locale.US)
                .format(new Date());
        StringBuilder out = new StringBuilder();
        out.append("Lethal Shot - log de bring-up\n");
        out.append("Gerado em: ").append(generated).append("\n");
        out.append("Versao: ").append(VERSION).append("\n");
        out.append("Aparelho: ").append(Build.MANUFACTURER).append(" ")
                .append(Build.MODEL).append(" | Android ")
                .append(Build.VERSION.RELEASE).append(" (API ")
                .append(Build.VERSION.SDK_INT).append(")\n");
        out.append("ABI: ").append(String.join(", ", Build.SUPPORTED_ABIS)).append("\n");
        out.append("Nativo: ").append(nativeStatus()).append("\n");
        out.append("\n--- Log da sessao ---\n");
        synchronized (sessionLog) {
            out.append(sessionLog);
        }
        return out.toString();
    }

    private void writeLogFile(Uri uri) {
        String content = buildLogExport();
        new Thread(() -> {
            try (OutputStream stream = getContentResolver().openOutputStream(uri, "wt")) {
                if (stream == null) {
                    log("Log nao salvo: nao consegui abrir o destino.");
                    return;
                }
                try (OutputStreamWriter writer = new OutputStreamWriter(
                        stream, StandardCharsets.UTF_8)) {
                    writer.write(content);
                }
            } catch (IOException | RuntimeException e) {
                log("Log nao salvo: " + e.getMessage());
                return;
            }
            log("Log .txt salvo: " + displayName(uri)
                    + ". Envie esse arquivo no chat.");
        }, "log-export").start();
    }

    private void chooseFolder() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION
                | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
        startActivityForResult(intent, REQUEST_FOLDER);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (resultCode != RESULT_OK || data == null) {
            log(requestCode == REQUEST_SAVE_LOG
                    ? "Salvar log cancelado." : "Selecao cancelada.");
            return;
        }
        if (requestCode == REQUEST_SAVE_LOG) {
            Uri logUri = data.getData();
            if (logUri == null) {
                log("Log nao salvo: destino invalido (sem URI).");
                return;
            }
            writeLogFile(logUri);
            return;
        }
        if (requestCode == REQUEST_XISO) {
            Uri xisoUri = data.getData();
            if (xisoUri == null) {
                log("Arquivo invalido (sem URI).");
                return;
            }
            takePersistable(xisoUri);
            getSharedPreferences(PREFS, MODE_PRIVATE).edit()
                    .putString(KEY_XISO, xisoUri.toString()).commit();
            log("Arquivo escolhido: " + displayName(xisoUri));
            validateXiso(xisoUri);
            return;
        }
        if (requestCode != REQUEST_FOLDER) {
            return;
        }
        Uri uri = data.getData();
        if (uri == null) {
            log("Pasta invalida (sem URI).");
            return;
        }
        takePersistable(uri);
        SharedPreferences prefs = getSharedPreferences(PREFS, MODE_PRIVATE);
        prefs.edit().putString(KEY_FOLDER, uri.toString()).commit();
        log("Pasta do jogo: " + uri);
        log("Guardada. O boot a partir dela entra na proxima iteracao do runtime.");
    }

    private void takePersistable(Uri uri) {
        try {
            getContentResolver().takePersistableUriPermission(
                    uri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
        } catch (SecurityException e) {
            log("Aviso: permissao persistente recusada: " + e.getMessage());
        }
    }

    private String displayName(Uri uri) {
        try (Cursor cursor = getContentResolver().query(
                uri, new String[]{OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) {
                String name = cursor.getString(0);
                if (name != null) {
                    return name;
                }
            }
        } catch (RuntimeException ignored) {
            // Nome e so cosmetico; a validacao usa o conteudo.
        }
        return String.valueOf(uri.getLastPathSegment());
    }

    private void validateXiso(Uri uri) {
        log("Validando imagem .iso/.xiso pelo conteudo (so metadados, sem extrair nada)...");
        new Thread(() -> {
            XisoValidator.Report report;
            try (ParcelFileDescriptor descriptor =
                         getContentResolver().openFileDescriptor(uri, "r")) {
                if (descriptor == null) {
                    log("Imagem recusada: nao consegui abrir o arquivo.");
                    return;
                }
                FileInputStream stream = new FileInputStream(descriptor.getFileDescriptor());
                XisoValidator.Reader reader = new XisoValidator.Reader() {
                    @Override
                    public long size() throws IOException {
                        return descriptor.getStatSize();
                    }

                    @Override
                    public byte[] readAt(long offset, int length) throws IOException {
                        byte[] buffer = new byte[length];
                        int read = 0;
                        synchronized (stream) {
                            stream.getChannel().position(offset);
                            while (read < length) {
                                int chunk = stream.read(buffer, read, length - read);
                                if (chunk < 0) {
                                    throw new IOException("fim de arquivo em " + (offset + read));
                                }
                                read += chunk;
                            }
                        }
                        return buffer;
                    }
                };
                report = XisoValidator.validate(reader);
            } catch (IOException | RuntimeException e) {
                log("Imagem recusada: erro ao abrir: " + e.getMessage());
                return;
            }
            for (String line : report.lines) {
                log(line);
            }
            if (!report.accepted) {
                log("Escolha outro arquivo .iso/.xiso ou a pasta extraida.");
            } else {
                acceptedXiso = uri;
                runOnUiThread(() -> bootButton.setEnabled(true));
                log("ISO pronto. Boot NAO automatico: toque em 'Tentar boot do jogo (manual)' quando quiser.");
                log("Se crashar, reabra o app: ele entra em modo seguro sem bootar e o log .txt traz o crash.");
            }
        }, "xiso-validate").start();
    }

    private void bootFromIso(Uri uri) {
        getSharedPreferences(PREFS, MODE_PRIVATE).edit()
                .putBoolean(KEY_BOOTING, true).commit();
        runOnUiThread(() -> bootButton.setEnabled(false));
        log("Boot manual: iniciando runtime com codigo gerado a partir deste ISO...");
        new Thread(() -> {
            try (ParcelFileDescriptor descriptor =
                         getContentResolver().openFileDescriptor(uri, "r")) {
                if (descriptor == null) {
                    log("Boot recusado: nao consegui reabrir o ISO.");
                    return;
                }
                int fd = descriptor.detachFd();
                String stages = nativeBoot(fd, getFilesDir().getAbsolutePath());
                for (String line : stages.split("\n")) log(line);
            } catch (IOException | RuntimeException e) {
                log("Boot recusado: " + e.getMessage());
                return;
            }
            // Da tempo do guest abrir arquivos; o log do runtime entra
            // inteiro no .txt, so com nomes de arquivo e diagnostico.
            try { Thread.sleep(20000); } catch (InterruptedException ignored) {}
            String runtime = nativeBootLog(getFilesDir().getAbsolutePath());
            log("Log do runtime apos 20 s de boot:");
            if (runtime == null || runtime.isEmpty()) {
                log("runtime| (vazio)");
            } else {
                for (String line : runtime.split("\n")) log("runtime| " + line);
            }
            getSharedPreferences(PREFS, MODE_PRIVATE).edit()
                    .putBoolean(KEY_BOOTING, false).commit();
            log("Boot sobreviveu a janela de 20 s; marcador anti-loop limpo.");
            log("Gere o log .txt e envie no chat.");
        }, "guest-boot").start();
    }

    private String readCrashLog() {
        File file = new File(getFilesDir(), "crash.log");
        if (!file.exists()) return "";
        try {
            byte[] bytes = java.nio.file.Files.readAllBytes(file.toPath());
            return new String(bytes, StandardCharsets.UTF_8).trim();
        } catch (IOException | RuntimeException e) {
            return "crash.log ilegivel: " + e.getMessage();
        }
    }

    private void log(String line) {
        if (Thread.currentThread() != getMainLooper().getThread()) {
            runOnUiThread(() -> log(line));
            return;
        }
        String stamp = new SimpleDateFormat("HH:mm:ss", Locale.US).format(new Date());
        String entry = "[" + stamp + "] " + line + "\n";
        synchronized (sessionLog) {
            sessionLog.append(entry);
        }
        logView.append(entry);
        scrollView.post(() -> scrollView.fullScroll(ScrollView.FOCUS_DOWN));
        File dir = getExternalFilesDir(null);
        if (dir != null) {
            try (FileWriter writer = new FileWriter(new File(dir, "bringup.log"), true)) {
                writer.write(entry);
            } catch (IOException ignored) {
                // Log em tela continua sendo a fonte principal nesta etapa.
            }
        }
    }
}
