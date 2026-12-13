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
     * Plots BOTH Index_Resp and Index_Eat (history + projection) overlaid on a single chart.
     */
    public static void renderCombinedChart(JPanel targetPanel, Map<String, String> data) {
        XYChart chart = new XYChartBuilder()
                .width(580)
                .height(350)
                .title("Evolució Clínica (Respiratòria vs. Deglució)")
                .xAxisTitle("Dia")
                .yAxisTitle("Índex (%)")
                .build();

        chart.getStyler().setLegendPosition(Styler.LegendPosition.OutsideE);
        chart.getStyler().setChartBackgroundColor(Color.WHITE);
        chart.getStyler().setPlotBackgroundColor(Color.WHITE);
        chart.getStyler().setYAxisMin(0.0);
        chart.getStyler().setYAxisMax(105.0);

        List<Double> respHistX = new ArrayList<>(), respHistY = new ArrayList<>();
        List<Double> respProjX = new ArrayList<>(), respProjY = new ArrayList<>();
        List<Double> respUpY   = new ArrayList<>(), respLowY  = new ArrayList<>();
        parseSeries(data.get("RESP_HISTORY"), respHistX, respHistY, null, null);
        parseSeries(data.get("RESP_PROJ"), respProjX, respProjY, respUpY, respLowY);

        List<Double> eatHistX = new ArrayList<>(), eatHistY = new ArrayList<>();
        List<Double> eatProjX = new ArrayList<>(), eatProjY = new ArrayList<>();
        List<Double> eatUpY   = new ArrayList<>(), eatLowY  = new ArrayList<>();
        parseSeries(data.get("EAT_HISTORY"), eatHistX, eatHistY, null, null);
        parseSeries(data.get("EAT_PROJ"), eatProjX, eatProjY, eatUpY, eatLowY);

        // Connect projection to last historical point only if they don't already share the same day
        connectSeries(respHistX, respHistY, respProjX, respProjY, respUpY, respLowY);
        connectSeries(eatHistX, eatHistY, eatProjX, eatProjY, eatUpY, eatLowY);

        Color respColor = new Color(33, 150, 243); // Blue
        Color eatColor  = new Color(0, 150, 136);  // Teal

        // 1. Respiratory Series (History + Projection)
        addSeries(chart, "Respiratòria (Hist.)", respHistX, respHistY, respColor, true, false, 2.4f);
        addSeries(chart, "Respiratòria (Proj.)", respProjX, respProjY, respColor, false, true, 2.2f);

        // 2. Swallowing / Nutrition Series (History + Projection)
        addSeries(chart, "Deglució (Hist.)", eatHistX, eatHistY, eatColor, true, false, 2.4f);
        addSeries(chart, "Deglució (Proj.)", eatProjX, eatProjY, eatColor, false, true, 2.2f);

        // 3. Determine full X-axis span (through Day 393+)
        double minX = 0.0;
        double maxX = 60.0;
        for (List<Double> xs : List.of(respHistX, respProjX, eatHistX, eatProjX)) {
            if (!xs.isEmpty()) {
                maxX = Math.max(maxX, xs.get(xs.size() - 1));
            }
        }

        // 4. Critical Thresholds (50% Resp, 45% Eat)
        addSeries(chart, "Crític Resp. (50%)", List.of(minX, maxX), List.of(50.0, 50.0),
                new Color(220, 53, 69), false, true, 1.6f);
        addSeries(chart, "Crític Degl. (45%)", List.of(minX, maxX), List.of(45.0, 45.0),
                new Color(255, 152, 0), false, true, 1.6f);

        targetPanel.removeAll();
        targetPanel.setLayout(new BorderLayout());
        targetPanel.add(new XChartPanel<>(chart), BorderLayout.CENTER);
        targetPanel.revalidate();
        targetPanel.repaint();
    }

    private static void connectSeries(List<Double> histX, List<Double> histY,
                                      List<Double> projX, List<Double> projY,
                                      List<Double> upY, List<Double> lowY) {
        if (histX.isEmpty() || projX.isEmpty()) return;
        double lastHistX = histX.get(histX.size() - 1);
        double lastHistY = histY.get(histY.size() - 1);
        if (Math.abs(lastHistX - projX.get(0)) > 1e-6) {
            projX.add(0, lastHistX);
            projY.add(0, lastHistY);
            if (upY != null && !upY.isEmpty()) upY.add(0, lastHistY);
            if (lowY != null && !lowY.isEmpty()) lowY.add(0, lastHistY);
        }
    }

    private static void addSeries(XYChart chart, String name, List<Double> x, List<Double> y,
                                  Color color, boolean showMarkers, boolean dashed, float width) {
        if (x.isEmpty()) return;
        XYSeries s = chart.addSeries(name, x, y);
        s.setLineColor(color);
        s.setMarkerColor(color);
        s.setMarker(showMarkers ? SeriesMarkers.CIRCLE : SeriesMarkers.NONE);
        if (dashed) {
            s.setLineStyle(new BasicStroke(width, BasicStroke.CAP_BUTT, BasicStroke.JOIN_MITER,
                    10.0f, new float[]{6.0f, 5.0f}, 0.0f));
        } else {
            s.setLineStyle(new BasicStroke(width));
        }
    }

    /**
     * Parses both 2-part ("day:val") and 4-part ("day:val:upper:lower") semicolon/comma-separated entries.
     */
    private static void parseSeries(String raw, List<Double> xs, List<Double> ys,
                                    List<Double> uppers, List<Double> lowers) {
        if (raw == null || raw.isBlank() || raw.equalsIgnoreCase("NONE")) return;
        for (String token : raw.split("[,;]")) {
            String[] parts = token.trim().split(":");
            if (parts.length >= 2) {
                try {
                    xs.add(Double.parseDouble(parts[0].trim()));
                    ys.add(Double.parseDouble(parts[1].trim()));
                    if (uppers != null && parts.length >= 3) {
                        uppers.add(Double.parseDouble(parts[2].trim()));
                    }
                    if (lowers != null && parts.length >= 4) {
                        lowers.add(Double.parseDouble(parts[3].trim()));
                    }
                } catch (NumberFormatException ignored) {
                }
            }
        }
    }
}