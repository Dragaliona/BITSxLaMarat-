/*
 * Click nbfs://nbhost/SystemFileSystem/Templates/Licenses/license-default.txt to change this license
 * Click nbfs://nbhost/SystemFileSystem/Templates/Classes/Class.java to edit this template
 */
package local.migmigbyte.bits;

/**
 *
 * @author Marcel
 */

public class CSVRow {
    
    public static String CSV_HEADER = "SubjectID,Subgroup,Age,Sex,Day,FVC_pct,Resp_ALSFRS,Index_Resp,Swallowing,Weight_kg,Weight_pct,Index_Eat,Has_Gastrostomy";     
    
    public int subjectID;
    public int subgroup;
    public int age;
    public String sex;
    public int day;
    public double fvc_pct;
    public double resp_ALSFRS;
    public double index_Resp;
    public double swallowing;
    public double weight_kg;
    public double weight_pct;
    public double index_Eat;
    public boolean has_Gastrostomy;

    public CSVRow(int subjectID, int subgroup,
            int age, String sex,
            int day, double fvc_pct,
            double resp_ALSFRS, double index_Resp,
            double swallowing, double weight_kg, 
            double weight_pct, double index_Eat, 
            boolean has_Gastrostomy) {
        
        this.subjectID = subjectID;
        this.subgroup = subgroup;
        this.age = age;
        this.sex = sex;
        this.day = day;
        this.fvc_pct = fvc_pct;
        this.resp_ALSFRS = resp_ALSFRS;
        this.index_Resp = index_Resp;
        this.swallowing = swallowing;
        this.weight_kg = weight_kg;
        this.weight_pct = weight_pct;
        this.index_Eat = index_Eat;
        this.has_Gastrostomy = has_Gastrostomy;
    }
    
    public CSVRow(String str) {
        String[] components = str.split(",");
        
        subjectID = Integer.parseInt(components[0]);
        subgroup = Integer.parseInt(components[1]);
        age = Integer.parseInt(components[2]);
        sex = components[3];
        day = Integer.parseInt(components[4]);
        fvc_pct = Double.parseDouble(components[5]);
        resp_ALSFRS = Double.parseDouble(components[6]);
        index_Resp = Double.parseDouble(components[7]);
        swallowing = Double.parseDouble(components[8]);
        weight_kg = Double.parseDouble(components[9]);
        weight_pct = Double.parseDouble(components[10]);
        index_Eat = Double.parseDouble(components[11]);
        has_Gastrostomy = (components[12].equals("1"));
        
        
    }
    
    @Override
    public String toString() {
        StringBuilder sb = new StringBuilder();
        
        sb.append(subjectID)
                .append(",")
                .append(subgroup)
                .append(",")
                .append(age)
                .append(",")
                .append(sex)
                .append(",")
                .append(day)
                .append(",")
                .append(fvc_pct)
                .append(",")
                .append(resp_ALSFRS)
                .append(",")
                .append(index_Resp)
                .append(",")
                .append(swallowing)
                .append(",")
                .append(weight_kg)
                .append(",")
                .append(weight_pct)
                .append(",")
                .append(index_Eat)
                .append(",")
                .append((has_Gastrostomy ? 1 : 0));
        
        
        return sb.toString();
    }
    
        
}
        
        
        
        
