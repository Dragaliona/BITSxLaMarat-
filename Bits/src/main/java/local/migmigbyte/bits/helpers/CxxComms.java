/*
 * Click nbfs://nbhost/SystemFileSystem/Templates/Licenses/license-default.txt to change this license
 * Click nbfs://nbhost/SystemFileSystem/Templates/Classes/Class.java to edit this template
 */
package local.migmigbyte.bits.helpers;

import java.io.BufferedReader;
import java.io.BufferedWriter;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.function.Consumer;
import javax.swing.SwingUtilities;

/**
 *
 * @author Marcel, Gemini Hidrogen
 * 
 * API for C++ <--> Java communication:
 *      proc|n|row|...|row|EOF --> Process data from user.
 *      We keep doing acks    
 *      Returns: Serialized class of data result
 * 
 * Aaand it's actually just that!     
 * 
 */
public class CxxComms {
    private static CxxComms instance;
    private Process process;
    private BufferedWriter toCpp;
    private BufferedReader fromCpp;
    private final ExecutorService executor = Executors.newSingleThreadExecutor();

    private CxxComms() throws IOException {
        // Point to your compiled C++ binary
        ProcessBuilder pb = new ProcessBuilder("./backend_cpp");
        pb.redirectErrorStream(true); // Merges std::cerr into std::cout so stderr buffer never deadlocks
        process = pb.start();

        toCpp = new BufferedWriter(new OutputStreamWriter(process.getOutputStream(), StandardCharsets.UTF_8));
        fromCpp = new BufferedReader(new InputStreamReader(process.getInputStream(), StandardCharsets.UTF_8));
    }

    public static synchronized CxxComms getInstance() throws IOException {
        if (instance == null || !instance.process.isAlive()) {
            instance = new CxxComms();
        }
        return instance;
    }

    // Synchronous request/response over unnamed pipe
    public synchronized String sendCommand(String command) throws IOException {
        toCpp.write(command);
        toCpp.newLine();
        toCpp.flush(); // Critical: pushes bytes into pipe immediately
        return fromCpp.readLine(); // Blocks until C++ prints a '\n' and flushes
    }

    // Safe helper to call directly from Swing button clicks
    public void sendAsync(String command, Consumer<String> onSuccess, Consumer<Exception> onError) {
        executor.submit(() -> {
            try {
                String reply = sendCommand(command);
                SwingUtilities.invokeLater(() -> onSuccess.accept(reply));
            } catch (Exception e) {
                SwingUtilities.invokeLater(() -> onError.accept(e));
            }
        });
    }
    
    
}
