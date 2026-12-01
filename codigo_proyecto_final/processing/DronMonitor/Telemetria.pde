import java.io.PrintWriter;
import java.io.FileWriter;
import java.io.BufferedWriter;
import java.io.IOException;

/**
 * TelemetriaCSV.pde - Guarda muestras continuas de ejes, botones y estados en un archivo CSV.
 */
class TelemetriaCSV {
  PrintWriter out;
  String rutaArchivo;
  boolean grabando = true;
  long filasGuardadas = 0;

  TelemetriaCSV(String nombreBase) {
    String stamp = year() + "-" + nf(month(), 2) + "-" + nf(day(), 2) + "_" +
                   nf(hour(), 2) + "-" + nf(minute(), 2) + "-" + nf(second(), 2);
    rutaArchivo = sketchPath(nombreBase + "_" + stamp + ".csv");
    abrirArchivo();
  }

  void abrirArchivo() {
    try {
      FileWriter fw = new FileWriter(rutaArchivo, true);
      out = new PrintWriter(new BufferedWriter(fw));
      out.println("ms_app,throttle,yaw,pitch,roll,btn_izq,btn_der,estado_control,estado_app");
      out.flush();
    } catch (IOException e) {
      println("Error al abrir CSV de telemetria: " + e.getMessage());
      out = null;
    }
  }

  void registrarMuestra(int msApp, float throttle, float yaw, float pitch, float roll,
                       boolean bIzq, boolean bDer, int estControl, int estApp) {
    if (!grabando || out == null) return;
    out.println(msApp + "," +
                nf(throttle, 0, 1) + "," +
                nf(yaw, 0, 1) + "," +
                nf(pitch, 0, 1) + "," +
                nf(roll, 0, 1) + "," +
                (bIzq ? 1 : 0) + "," +
                (bDer ? 1 : 0) + "," +
                estControl + "," +
                estApp);
    filasGuardadas++;

    // Flush periódico para no perder datos si se corta la app
    if (filasGuardadas % 50 == 0) {
      out.flush();
    }
  }

  void alternarGrabacion() {
    grabando = !grabando;
    if (out != null) out.flush();
  }

  void cerrar() {
    if (out != null) {
      out.flush();
      out.close();
      out = null;
    }
  }
}
