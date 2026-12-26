package app.stremioorigin.phone;

import android.app.AlarmManager;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.os.Build;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.InputStream;
import java.util.Calendar;

/* Lumen: a new episode told by the phone, the app open or not. The app writes what comes out and when (core/calx.c:
   <files>/alerts.json, the titles whose bell is on); one alarm waits for the next one, tells it, and sets the one after.
   Set again after the phone starts, or the app is updated. */
public class Alerts extends BroadcastReceiver {
    static final String CH = "episodes", FIRE = "app.lumen.phone.ALERT";

    static JSONObject read(Context c) {
        try { InputStream in = new FileInputStream(new File(c.getFilesDir(), "alerts.json")); ByteArrayOutputStream o = new ByteArrayOutputStream(); byte[] b = new byte[8192]; int n;
            while ((n = in.read(b)) > 0) o.write(b, 0, n); in.close(); return new JSONObject(o.toString("UTF-8")); } catch (Throwable e) { return new JSONObject(); } }
    /* when it is told: its own hour, two minutes after; only the day known, nine in the morning */
    static long moment(JSONObject o) { long at = (long) (o.optDouble("at", 0) * 1000); if (o.optBoolean("timed")) return at + 120000L;
        Calendar k = Calendar.getInstance(); k.setTimeInMillis(at); k.set(Calendar.HOUR_OF_DAY, 9); k.set(Calendar.MINUTE, 0); k.set(Calendar.SECOND, 0); return k.getTimeInMillis(); }
    static String key(JSONObject o) { return o.optString("id") + "@" + (long) o.optDouble("at", 0); }

    static PendingIntent alarm(Context c) { return PendingIntent.getBroadcast(c, 41, new Intent(c, Alerts.class).setAction(FIRE), PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE); }
    static synchronized void schedule(Context c) {
        try { AlarmManager am = (AlarmManager) c.getSystemService(Context.ALARM_SERVICE); if (am == null) return; JSONArray a = read(c).optJSONArray("alerts"); SharedPreferences p = c.getSharedPreferences("alerts", 0); long now = System.currentTimeMillis(), next = Long.MAX_VALUE;
            for (int i = 0; a != null && i < a.length(); i++) { JSONObject o = a.getJSONObject(i); long t = moment(o); if (p.getBoolean(key(o), false)) continue; if (t <= now) { if (now - t < 20 * 3600000L && p.getLong("since:" + o.optString("id"), now) < t) t = now + 5000; else continue; } if (t < next) next = t; }
            am.cancel(alarm(c)); if (next == Long.MAX_VALUE) return;
            if (Build.VERSION.SDK_INT >= 23) am.setAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, next, alarm(c)); else am.set(AlarmManager.RTC_WAKEUP, next, alarm(c));
            android.util.Log.i("StremioOrigin", "[alerts] next at " + new java.util.Date(next)); } catch (Throwable e) { android.util.Log.e("StremioOrigin", "[alerts] " + e); } }
    /* from the app: the file has changed */
    static void sync(final Context c) { new Thread(() -> { synchronized (Alerts.class) { try { SharedPreferences p = c.getSharedPreferences("alerts", 0); SharedPreferences.Editor e = p.edit(); JSONArray a = read(c).optJSONArray("alerts"); long now = System.currentTimeMillis();
            for (int i = 0; a != null && i < a.length(); i++) { String k = "since:" + a.getJSONObject(i).optString("id"); if (!p.contains(k)) e.putLong(k, now); } /* (a bell just rung on: nothing already out is told) */
            for (String k : p.getAll().keySet()) { int q = k.lastIndexOf('@'); if (q > 0) try { if (now - Long.parseLong(k.substring(q + 1)) * 1000L > 40L * 86400000L) e.remove(k); } catch (Throwable x) { } } e.commit(); } catch (Throwable x) { } }
            schedule(c); NextWidget.refresh(c); }, "alerts").start(); }

    static Bitmap picture(String url, int max) { if (url == null || !url.startsWith("http")) return null;
        try { java.net.HttpURLConnection h = (java.net.HttpURLConnection) new java.net.URL(url).openConnection(); h.setConnectTimeout(5000); h.setReadTimeout(6000); h.setRequestProperty("User-Agent", "Mozilla/5.0"); Bitmap b = BitmapFactory.decodeStream(h.getInputStream()); h.disconnect(); if (b == null) return null;
            int w = b.getWidth(), g = b.getHeight(); if (w <= max && g <= max) return b; float k = Math.min((float) max / w, (float) max / g); return Bitmap.createScaledBitmap(b, Math.max(1, Math.round(w * k)), Math.max(1, Math.round(g * k)), true); } catch (Throwable e) { return null; } }
    static PendingIntent open(Context c, JSONObject o, int code) { Intent i = new Intent(c, MainActivity.class).setAction("open:" + o.optString("id")).setFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_SINGLE_TOP).putExtra("openTitle", o.optString("type") + "|" + o.optString("id"));
        return PendingIntent.getActivity(c, code, i, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE); }
    static void tell(Context c, JSONObject o) {
        NotificationManager nm = (NotificationManager) c.getSystemService(Context.NOTIFICATION_SERVICE); if (nm == null) return;
        if (Build.VERSION.SDK_INT >= 26) nm.createNotificationChannel(new NotificationChannel(CH, "Epis\u00f3dios novos", NotificationManager.IMPORTANCE_DEFAULT));
        Notification.Builder b = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(c, CH) : new Notification.Builder(c); int id = ("ep" + o.optString("id")).hashCode();
        b.setSmallIcon(R.drawable.ic_stat_origin).setColor(0xFF8C5CFF).setContentTitle(o.optBoolean("film") ? "Estreia hoje: " + o.optString("name") : "Epis\u00f3dio novo de " + o.optString("name")).setContentText(o.optString("line")).setAutoCancel(true).setShowWhen(true).setContentIntent(open(c, o, id));
        Bitmap p = picture(o.optString("poster"), 400); if (p != null) b.setLargeIcon(p); nm.notify(id, b.build()); }

    @Override public void onReceive(final Context c0, Intent in) {
        final Context c = c0.getApplicationContext(); final boolean fire = in != null && FIRE.equals(in.getAction()); final PendingResult pr = goAsync();
        new Thread(() -> { try { if (fire) { JSONArray a = read(c).optJSONArray("alerts"); SharedPreferences p = c.getSharedPreferences("alerts", 0); long now = System.currentTimeMillis(); int told = 0;
                for (int i = 0; a != null && i < a.length() && told < 6; i++) { JSONObject o = a.getJSONObject(i); long t = moment(o); if (t > now + 60000 || now - t > 20 * 3600000L || p.getBoolean(key(o), false) || p.getLong("since:" + o.optString("id"), 0) > t) continue; p.edit().putBoolean(key(o), true).commit(); tell(c, o); told++; } }
            schedule(c); NextWidget.refresh(c); } catch (Throwable e) { android.util.Log.e("StremioOrigin", "[alerts] " + e); } finally { pr.finish(); } }, "alerts").start(); }
}
