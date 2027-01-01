package com.kapro.lethalshot;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Set;

/**
 * Validacao estrutural de imagem XISO/XDVDFS (Xbox original).
 *
 * Le somente metadados: descritor de volume, tabelas de diretorio e o
 * cabecalho/certificado do default.xbe. Nao extrai, nao copia e nao
 * expoe conteudo do jogo; o relatorio traz apenas nomes esperados
 * (default.xbe, Media), tamanhos e o title id.
 *
 * Formato (xboxdevwiki XDVDFS): setores de 2048 bytes, descritor no
 * setor 32 da particao do jogo com magic MICROSOFT*XBOX*MEDIA no
 * inicio e no fim do setor, diretorios como arvore binaria de
 * entradas alinhadas a 4 bytes.
 */
public final class XisoValidator {

    public interface Reader {
        long size() throws IOException;

        /** Le exatamente length bytes a partir de offset, ou lanca. */
        byte[] readAt(long offset, int length) throws IOException;
    }

    public static final class Report {
        public final List<String> lines = new ArrayList<>();
        public boolean accepted;
        public boolean fatalFrameNtscU;
    }

    private static final int SECTOR = 2048;
    private static final byte[] MAGIC =
            "MICROSOFT*XBOX*MEDIA".getBytes(StandardCharsets.US_ASCII);
    // Bases conhecidas da particao do jogo: XISO aparado, XGD1, XGD2,
    // XGD3 e duas vistas em imagens de desenvolvimento.
    private static final long[] PARTITION_OFFSETS = {
            0L, 0x18300000L, 0xFD90000L, 0x2080000L, 0xFB20L, 0x20600L
    };
    private static final int ATTR_DIRECTORY = 0x10;
    private static final int MAX_DIR_BYTES = 32 * 1024 * 1024;
    private static final int MAX_ENTRIES = 100_000;
    private static final int MAX_DEPTH = 10;

    // Copia alvo do port: Fatal Frame 1, Xbox original, NTSC-U.
    static final long EXPECTED_TITLE_ID = 0x54430004L;
    static final long EXPECTED_XBE_SIZE = 1_773_568L;

    private XisoValidator() {
    }

    private static final class Entry {
        final String name;
        final long sector;
        final long size;
        final boolean directory;

        Entry(String name, long sector, long size, boolean directory) {
            this.name = name;
            this.sector = sector;
            this.size = size;
            this.directory = directory;
        }
    }

    public static Report validate(Reader reader) {
        Report report = new Report();
        try {
            run(reader, report);
        } catch (IOException e) {
            report.lines.add("Imagem: erro de leitura: " + e.getMessage());
        } catch (RuntimeException e) {
            report.lines.add("Imagem: estrutura invalida: " + e.getMessage());
        }
        return report;
    }

    private static void run(Reader reader, Report report) throws IOException {
        long fileSize = reader.size();
        report.lines.add("Imagem: arquivo de " + human(fileSize) + " (" + fileSize + " bytes).");
        if (fileSize < 33L * SECTOR) {
            report.lines.add("Imagem recusada: arquivo pequeno demais para um XDVDFS.");
            return;
        }

        long partition = -1;
        long rootSector = 0;
        long rootSize = 0;
        for (long base : PARTITION_OFFSETS) {
            long descriptorAt = base + 32L * SECTOR;
            if (descriptorAt + SECTOR > fileSize) {
                continue;
            }
            byte[] descriptor = reader.readAt(descriptorAt, SECTOR);
            if (matchesMagic(descriptor, 0) && matchesMagic(descriptor, SECTOR - MAGIC.length)) {
                partition = base;
                rootSector = u32(descriptor, 20);
                rootSize = u32(descriptor, 24);
                break;
            }
        }
        if (partition < 0) {
            report.lines.add("Imagem recusada: assinatura XDVDFS (MICROSOFT*XBOX*MEDIA) nao encontrada.");
            report.lines.add("Confira se o arquivo e mesmo um .iso/.xiso de Xbox original, sem compactacao (zip/rar nao serve).");
            return;
        }
        report.lines.add(partition == 0
                ? "Formato reconhecido pelo conteudo: XISO (particao do jogo aparada, assinatura XDVDFS OK)."
                : "Formato reconhecido pelo conteudo: ISO de disco completo (particao do jogo em "
                        + hex(partition) + ", assinatura XDVDFS OK).");
        if (rootSize < 14 || rootSize > MAX_DIR_BYTES
                || partition + rootSector * SECTOR + rootSize > fileSize) {
            report.lines.add("Imagem recusada: tabela raiz fora dos limites (setor "
                    + rootSector + ", " + rootSize + " bytes).");
            return;
        }

        List<Entry> root = readDirectory(reader, partition, rootSector, rootSize);
        Entry xbe = null;
        Entry media = null;
        for (Entry entry : root) {
            if (entry.name.equalsIgnoreCase("default.xbe")) {
                xbe = entry;
            } else if (entry.name.equalsIgnoreCase("Media")) {
                media = entry;
            }
        }
        report.lines.add("Imagem: raiz com " + root.size() + " entradas.");

        if (xbe == null || xbe.directory) {
            report.lines.add("Imagem recusada: default.xbe nao encontrado na raiz.");
            return;
        }
        report.lines.add("Imagem: default.xbe presente (" + human(xbe.size) + ").");
        if (xbe.size != EXPECTED_XBE_SIZE) {
            report.lines.add("Aviso: tamanho do default.xbe difere do esperado para o "
                    + "Fatal Frame NTSC-U (" + EXPECTED_XBE_SIZE + " bytes).");
        }

        if (media == null || !media.directory) {
            report.lines.add("Imagem recusada: pasta Media/ nao encontrada na raiz.");
            return;
        }
        long[] mediaStats = scanTree(reader, partition, media);
        report.lines.add("Imagem: Media/ presente (" + mediaStats[0] + " arquivos, "
                + human(mediaStats[1]) + " no total).");

        long titleId = readTitleId(reader, partition, xbe, report);
        if (titleId >= 0) {
            report.lines.add("Imagem: title id do default.xbe = " + hex(titleId) + ".");
            report.fatalFrameNtscU = titleId == EXPECTED_TITLE_ID
                    && xbe.size == EXPECTED_XBE_SIZE;
            if (titleId != EXPECTED_TITLE_ID) {
                report.lines.add("Aviso: title id diferente do Fatal Frame 1 ("
                        + hex(EXPECTED_TITLE_ID) + "); o port foi feito para essa copia.");
            }
        }

        report.accepted = true;
        report.lines.add(report.fatalFrameNtscU
                ? "ISO/XISO ACEITO: Fatal Frame 1 Xbox NTSC-U reconhecido e guardado."
                : "ISO/XISO ACEITO estruturalmente e guardado (confira os avisos acima).");
        report.lines.add("Proxima etapa: ligar o runtime recompilado para ler o jogo direto desta imagem. Ainda nao boota.");
    }

    /** Cabecalho XBE: magic XBEH, base em 0x104, certificado em 0x118; title id no certificado +8. */
    private static long readTitleId(Reader reader, long partition, Entry xbe, Report report)
            throws IOException {
        long xbeAt = partition + xbe.sector * SECTOR;
        if (xbe.size < 0x11C) {
            report.lines.add("Aviso: default.xbe pequeno demais para ler o cabecalho.");
            return -1;
        }
        byte[] head = reader.readAt(xbeAt, 0x11C);
        if (!(head[0] == 'X' && head[1] == 'B' && head[2] == 'E' && head[3] == 'H')) {
            report.lines.add("Aviso: default.xbe sem magic XBEH no cabecalho.");
            return -1;
        }
        long baseAddress = u32(head, 0x104);
        long certificateAddress = u32(head, 0x118);
        long certificateOffset = certificateAddress - baseAddress;
        if (certificateOffset < 0 || certificateOffset + 12 > xbe.size) {
            report.lines.add("Aviso: certificado do XBE fora dos limites; title id nao lido.");
            return -1;
        }
        byte[] certificate = reader.readAt(xbeAt + certificateOffset, 12);
        return u32(certificate, 8);
    }

    private static List<Entry> readDirectory(Reader reader, long partition,
                                             long sector, long size) throws IOException {
        if (size < 14 || size > MAX_DIR_BYTES) {
            throw new IOException("diretorio com tamanho invalido: " + size);
        }
        byte[] table = reader.readAt(partition + sector * SECTOR, (int) size);
        List<Entry> entries = new ArrayList<>();
        Set<Integer> visited = new HashSet<>();
        ArrayDeque<Integer> stack = new ArrayDeque<>();
        stack.push(0);
        while (!stack.isEmpty()) {
            int offset = stack.pop();
            if (offset == 0 && !entries.isEmpty()) {
                continue;
            }
            if (offset < 0 || offset + 14 > table.length || !visited.add(offset)) {
                continue;
            }
            int left = u16(table, offset);
            int right = u16(table, offset + 2);
            if (left == 0xFFFF && right == 0xFFFF) {
                continue; // preenchimento 0xFF de diretorio vazio/fim de setor
            }
            long entrySector = u32(table, offset + 4);
            long entrySize = u32(table, offset + 8);
            int attributes = table[offset + 12] & 0xFF;
            int nameLength = table[offset + 13] & 0xFF;
            if (nameLength == 0 || offset + 14 + nameLength > table.length) {
                continue;
            }
            String name = new String(table, offset + 14, nameLength, StandardCharsets.US_ASCII);
            entries.add(new Entry(name, entrySector, entrySize,
                    (attributes & ATTR_DIRECTORY) != 0 && entrySize > 0));
            if (entries.size() > MAX_ENTRIES) {
                throw new IOException("diretorio com entradas demais");
            }
            if (left != 0 && left != 0xFFFF) {
                stack.push(left * 4);
            }
            if (right != 0 && right != 0xFFFF) {
                stack.push(right * 4);
            }
        }
        return entries;
    }

    /** Conta arquivos e bytes sob um diretorio, com limites de profundidade e total. */
    private static long[] scanTree(Reader reader, long partition, Entry root) throws IOException {
        long files = 0;
        long bytes = 0;
        ArrayDeque<Entry> stack = new ArrayDeque<>();
        ArrayDeque<Integer> depths = new ArrayDeque<>();
        stack.push(root);
        depths.push(0);
        int seen = 0;
        while (!stack.isEmpty()) {
            Entry dir = stack.pop();
            int depth = depths.pop();
            if (depth > MAX_DEPTH || ++seen > MAX_ENTRIES) {
                continue;
            }
            for (Entry entry : readDirectory(reader, partition, dir.sector, dir.size)) {
                if (entry.directory) {
                    stack.push(entry);
                    depths.push(depth + 1);
                } else {
                    files++;
                    bytes += entry.size;
                }
            }
        }
        return new long[]{files, bytes};
    }

    private static boolean matchesMagic(byte[] data, int offset) {
        for (int i = 0; i < MAGIC.length; i++) {
            if (data[offset + i] != MAGIC[i]) {
                return false;
            }
        }
        return true;
    }

    private static int u16(byte[] data, int offset) {
        return (data[offset] & 0xFF) | ((data[offset + 1] & 0xFF) << 8);
    }

    private static long u32(byte[] data, int offset) {
        return (data[offset] & 0xFFL)
                | ((data[offset + 1] & 0xFFL) << 8)
                | ((data[offset + 2] & 0xFFL) << 16)
                | ((data[offset + 3] & 0xFFL) << 24);
    }

    static String human(long bytes) {
        if (bytes < 1024) {
            return bytes + " B";
        }
        double value = bytes;
        String[] units = {"KB", "MB", "GB"};
        int unit = -1;
        while (value >= 1024 && unit < units.length - 1) {
            value /= 1024;
            unit++;
        }
        return String.format(Locale.US, "%.1f %s", value, units[unit]);
    }

    private static String hex(long value) {
        return String.format(Locale.US, "0x%08X", value);
    }
}
