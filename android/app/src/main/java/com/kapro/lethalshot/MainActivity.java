package com.kapro.lethalshot;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.view.Gravity;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.io.FileWriter;
import java.io.IOException;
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
    private static final String PREFS = "lethalshot";
    private static final String KEY_FOLDER = "game_folder_uri";

    static {
        System.loadLibrary("main");
    }

    private TextView logView;
    private ScrollView scrollView;

    private native String nativeStatus();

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

        Button choose = new Button(this);
        choose.setText("Escolher pasta do jogo");
        choose.setOnClickListener(v -> chooseFolder());
        root.addView(choose);

        logView = new TextView(this);
        logView.setTextSize(13);
        logView.setTypeface(android.graphics.Typeface.MONOSPACE);
        scrollView = new ScrollView(this);
        scrollView.addView(logView);
        root.addView(scrollView, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f));

        setContentView(root);

        log("Lethal Shot bring-up 0.1");
        log("Aparelho: " + Build.MANUFACTURER + " " + Build.MODEL
                + " | Android " + Build.VERSION.RELEASE
                + " (API " + Build.VERSION.SDK_INT + ")");
        log("ABI: " + String.join(", ", Build.SUPPORTED_ABIS));
        log("Nativo: " + nativeStatus());

        String saved = getSharedPreferences(PREFS, MODE_PRIVATE)
                .getString(KEY_FOLDER, null);
        if (saved != null) {
            log("Pasta do jogo salva: " + saved);
            log("Proxima etapa: boot do runtime recompilado a partir desta pasta.");
        } else {
            log("Nenhuma pasta escolhida ainda.");
            log("Toque em 'Escolher pasta do jogo' e aponte para a pasta da sua copia (default.xbe + Media).");
        }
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
        if (requestCode != REQUEST_FOLDER || resultCode != RESULT_OK || data == null) {
            log("Selecao de pasta cancelada.");
            return;
        }
        Uri uri = data.getData();
        if (uri == null) {
            log("Pasta invalida (sem URI).");
            return;
        }
        try {
            getContentResolver().takePersistableUriPermission(
                    uri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
        } catch (SecurityException e) {
            log("Aviso: permissao persistente recusada: " + e.getMessage());
        }
        SharedPreferences prefs = getSharedPreferences(PREFS, MODE_PRIVATE);
        prefs.edit().putString(KEY_FOLDER, uri.toString()).apply();
        log("Pasta do jogo: " + uri);
        log("Guardada. O boot a partir dela entra na proxima iteracao do runtime.");
    }

    private void log(String line) {
        String stamp = new SimpleDateFormat("HH:mm:ss", Locale.US).format(new Date());
        String entry = "[" + stamp + "] " + line + "\n";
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
