/*
 * Click nbfs://nbhost/SystemFileSystem/Templates/Licenses/license-default.txt to change this license
 * Click nbfs://nbhost/SystemFileSystem/Templates/Classes/Class.java to edit this template
 */
package local.migmigbyte.bits;

import java.util.ArrayList;
import java.util.List;

/**
 *
 * @author Marcel
 */
public class DataPassage {
    
    private ArrayList<String> parameters;
    
    public DataPassage() {
        this.parameters = new ArrayList<>();
    }
    
    public DataPassage(DataPassage dp) {
        this.parameters = new ArrayList<>(dp.getParameters());
    }
    
    
    public void append(String s) {
        parameters.add(s);
        
    }
    
    
    @Override
    public String toString() {
        StringBuilder sb = new StringBuilder();
        
        for (String s : parameters) {
            sb.append(s).append("|");
        }
        
        return sb.append("EOF").toString();
    }
    
    public static DataPassage fromString(String str) {
        DataPassage dp = new DataPassage();
        
        for (String s : str.split("\\|")) dp.append(s);
        
        return dp;
    }

    public List<String> getParameters() {
        return parameters;
    }
    
    
    
}
