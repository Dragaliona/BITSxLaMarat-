package local.migmigbyte.bits.helpers;

import java.awt.BasicStroke;
import java.awt.BorderLayout;
import java.awt.Color;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import javax.swing.JPanel;
import org.knowm.xchart.XChartPanel;
import org.knowm.xchart.XYChart;
import org.knowm.xchart.XYChartBuilder;
import org.knowm.xchart.XYSeries;
import org.knowm.xchart.style.Styler;
import org.knowm.xchart.style.markers.SeriesMarkers;

public class PatientChartHelper {

    /**
     * Plots BOTH Index_Resp and Index_Eat overlaid on a single chart inside targetPanel.
     */
    public static void renderCombinedChart(JPanel targetPanel, Map<String, String> data) {
        XYChart chart = new XYChartBuilder()
                .width(560)
                .height(340)
                .title("Evolució Clínica (Respiratòria vs. Deglució)")
                .xAxisTitle("Dia")
                .yAxisTitle("Índex (%)")
                .build();

        // Styling: put legend outside on the right so it never blocks the data lines
        chart.getStyler().setLegendPosition(Styler.LegendPosition.OutsideE);
        chart.getStyler().setChartBackgroundColor(Color.WHITE);
        chart.getStyler().setPlotBackgroundColor(Color.WHITE);
        chart.getStyler().setYAxisMin(0.0);
        chart.getStyler().setYAxisMax(105.0);

        List<Double> respHistX = new ArrayList<>(), respHistY = new ArrayList<>();
        List<Double> respProjX = new ArrayList<>(), respProjY = new ArrayList<>();
        parsePairs(data.get("RESP_HISTORY"), respHistX, respHistY);
        parsePairs(data.get("RESP_PROJ"), respProjX, respProjY);

        List<Double> eatHistX = new ArrayList<>(), eatHistY = new ArrayList<>();
        List<Double> eatProjX = new ArrayList<>(), eatProjY = new ArrayList<>();
        parsePairs(data.get("EAT_HISTORY"), eatHistX, eatHistY);
        parsePairs(data.get("EAT_PROJ"), eatProjX, eatProjY);

        // Connect projections smoothly from the last historical points
        if (!respHistX.isEmpty() && !respProjX.isEmpty()) {
            respProjX.add(0, respHistX.get(respHistX.size() - 1));
            respProjY.add(0, respHistY.get(respHistY.size() - 1));
        }
        if (!eatHistX.isEmpty() && !eatProjX.isEmpty()) {
            eatProjX.add(0, eatHistX.get(eatHistX.size() - 1));
            eatProjY.add(0, eatHistY.get(eatHistY.size() - 1));
        }

        Color respColor = new Color(33, 150, 243); // Blue
        Color eatColor  = new Color(0, 150, 136);  // Teal

        // 1. Respiratory Series
        addSeries(chart, "Respiratòria (Hist.)", respHistX, respHistY, respColor, true, false);
        addSeries(chart, "Respiratòria (Proj.)", respProjX, respProjY, respColor, false, true);

        // 2. Swallowing / Nutrition Series
        addSeries(chart, "Deglució (Hist.)", eatHistX, eatHistY, eatColor, true, false);
        addSeries(chart, "Deglució (Proj.)", eatProjX, eatProjY, eatColor, false, true);

        // 3. Find X range for threshold lines
        double minX = 0.0;
        double maxX = 60.0;
        for (List<Double> xs : List.of(respHistX, respProjX, eatHistX, eatProjX)) {
            if (!xs.isEmpty()) {
                maxX = Math.max(maxX, xs.get(xs.size() - 1));
            }
        }

        // 4. Critical Thresholds (50% Resp, 45% Eat)
        addSeries(chart, "Crític Resp. (50%)", List.of(minX, maxX), List.of(50.0, 50.0),
                new Color(220, 53, 69), false, true);
        addSeries(chart, "Crític Degl. (45%)", List.of(minX, maxX), List.of(45.0, 45.0),
                new Color(255, 152, 0), false, true);

        targetPanel.removeAll();
        targetPanel.setLayout(new BorderLayout());
        targetPanel.add(new XChartPanel<>(chart), BorderLayout.CENTER);
        targetPanel.revalidate();
        targetPanel.repaint();
    }

    private static void addSeries(XYChart chart, String name, List<Double> x, List<Double> y,
                                  Color color, boolean showMarkers, boolean dashed) {
        if (x.isEmpty()) return;
        XYSeries s = chart.addSeries(name, x, y);
        s.setLineColor(color);
        s.setMarkerColor(color);
        s.setMarker(showMarkers ? SeriesMarkers.CIRCLE : SeriesMarkers.NONE);
        if (dashed) {
            s.setLineStyle(new BasicStroke(1.8f, BasicStroke.CAP_BUTT, BasicStroke.JOIN_MITER,
                    10.0f, new float[]{5.0f, 5.0f}, 0.0f));
        } else {
            s.setLineStyle(new BasicStroke(2.4f));
        }
    }

    private static void parsePairs(String raw, List<Double> xs, List<Double> ys) {
        if (raw == null || raw.isBlank() || raw.equalsIgnoreCase("NONE")) return;
        for (String token : raw.split("[,;]")) {
            String[] parts = token.trim().split(":");
            if (parts.length == 2) {
                try {
                    xs.add(Double.parseDouble(parts[0].trim()));
                    ys.add(Double.parseDouble(parts[1].trim()));
                } catch (NumberFormatException ignored) {
                }
            }
        }
    }
}