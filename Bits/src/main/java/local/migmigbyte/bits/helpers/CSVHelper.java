/*
 * Click nbfs://nbhost/SystemFileSystem/Templates/Licenses/license-default.txt to change this license
 * Click nbfs://nbhost/SystemFileSystem/Templates/Classes/Class.java to edit this template
 */
package local.migmigbyte.bits.helpers;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Stream;
import local.migmigbyte.bits.CSVRow;

/**
 *
 * @author Marcel
 */
public class CSVHelper {
    
    String filepath;
    
    public CSVHelper(String filepath) {
        this.filepath = filepath;
    }
    
    public void writeCSV(List<CSVRow> rows) {
        StringBuilder sb = new StringBuilder();
        
        
        sb.append(CSVRow.CSV_HEADER).append(",");
        rows.forEach(entry -> {
            sb.append("\n").append(entry);
        
        });
        
        sb.deleteCharAt(sb.length() - 1).append("\n");
        try {
            Files.writeString(Path.of("out/hardware.csv"), sb.toString(), StandardCharsets.UTF_8);
        } catch (IOException ex) {
            System.getLogger(CSVHelper.class.getName()).log(System.Logger.Level.ERROR, (String) null, ex);
        }
    }
    
    public List<CSVRow> reasCSV() {
        ArrayList<CSVRow> rows = new ArrayList<>();
        
        //File csv = new File(filepath);
        try (Stream<String> stream = Files.lines(Paths.get(filepath))) {
            
            stream.forEach(entry -> {
                if(entry.contains(CSVRow.CSV_HEADER)) ;
                else {
                    rows.add(new CSVRow(entry));
                }
            });
            
        } catch (IOException e) {
            System.getLogger(CSVHelper.class.getName()).log(System.Logger.Level.ERROR, (String) null, e);
            return new ArrayList<>();
        }
        
        return rows;
    }
    
}
