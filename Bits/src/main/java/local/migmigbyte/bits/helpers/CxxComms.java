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
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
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

    private CxxComms() {
        // Point to your compiled C++ binary
        //ProcessBuilder pb = new ProcessBuilder("./backend_cpp");
        //pb.redirectErrorStream(true); // Merges std::cerr into std::cout so stderr buffer never deadlocks
        //process = pb.start();

        
    }

    public static synchronized CxxComms getInstance() {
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
    
    public void fetchPatientData(String patientID, Consumer<HashMap<String, String>> onSuccess, Consumer<Exception> onError) {
        executor.submit(() -> {
            try {
                ProcessBuilder pb = new ProcessBuilder("../build/predictor", "./priors.txt", "patients_clean.csv", patientID);
                pb.redirectErrorStream(true); // Merges std::cerr into std::cout so stderr buffer never deadlocks
                process = pb.start();

                HashMap<String, String> reply = processPredictorOutput(
                        new BufferedReader(
                                new InputStreamReader(process.getInputStream(), StandardCharsets.UTF_8)
                        )
                );
                
                
                process.waitFor();
                
                SwingUtilities.invokeLater(() -> onSuccess.accept(reply));
            } catch (Exception e) {
                //SwingUtilities.invokeLater(() -> onError.accept(e));
                e.printStackTrace();
            }
        });
    }
    
    private HashMap<String, String> processPredictorOutput(BufferedReader from) {
        HashMap<String, String> map = new HashMap<>();
        
        from.lines().forEach(str -> {
            String[] entry = str.split("=");
            map.put(entry[0], entry[1]);
        });
        
        
        return map;
        
    }

    public void addNewPatient(List<String> parameters, Consumer<HashMap<String, String>> onSuccess, Consumer<Exception> onError) {
        executor.submit(() -> {
            try {
                ProcessBuilder pb = new ProcessBuilder(parameters);
                pb.redirectErrorStream(true); // Merges std::cerr into std::cout so stderr buffer never deadlocks
                process = pb.start();

                HashMap<String, String> reply = processPredictorOutput(
                        new BufferedReader(
                                new InputStreamReader(process.getInputStream(), StandardCharsets.UTF_8)
                        )
                );
                
                
                process.waitFor();
                
                SwingUtilities.invokeLater(() -> onSuccess.accept(reply));
            } catch (Exception e) {
                //SwingUtilities.invokeLater(() -> onError.accept(e));
                e.printStackTrace();
            }
        });
        //throw new UnsupportedOperationException("Not supported yet."); // Generated from nbfs://nbhost/SystemFileSystem/Templates/Classes/Code/GeneratedMethodBody
    }

    public void addNewData(List<String> parameters, Consumer<HashMap<String, String>> onSuccess, Consumer<Exception> onError) {
        executor.submit(() -> {
            try {
                ProcessBuilder pb = new ProcessBuilder(parameters);
                pb.redirectErrorStream(true); // Merges std::cerr into std::cout so stderr buffer never deadlocks
                process = pb.start();

                HashMap<String, String> reply = processPredictorOutput(
                        new BufferedReader(
                                new InputStreamReader(process.getInputStream(), StandardCharsets.UTF_8)
                        )
                );
                
                
                process.waitFor();
                
                SwingUtilities.invokeLater(() -> onSuccess.accept(reply));
            } catch (Exception e) {
                //SwingUtilities.invokeLater(() -> onError.accept(e));
                e.printStackTrace();
            }
        });
        //throw new UnsupportedOperationException("Not supported yet."); // Generated from nbfs://nbhost/SystemFileSystem/Templates/Classes/Code/GeneratedMethodBody
    }
   
    
    
}
