package app.stremioorigin.phone;

import android.app.PendingIntent;
import android.appwidget.AppWidgetManager;
import android.appwidget.AppWidgetProvider;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Shader;
import android.view.View;
import android.widget.RemoteViews;

import org.json.JSONArray;
import org.json.JSONObject;

import java.text.SimpleDateFormat;
import java.util.Calendar;
import java.util.Date;
import java.util.Locale;

/* Lumen: the home-screen widget: the next episode of what this person follows, on its own picture, with its day and
   hour. What it shows comes from the app's file (Alerts.read); a tap opens the title. */
public class NextWidget extends AppWidgetProvider {
    @Override public void onUpdate(Context c, AppWidgetManager m, int[] ids) { final PendingResult pr = goAsync(); final Context a = c.getApplicationContext(); new Thread(() -> { try { draw(a); } finally { pr.finish(); } }, "widget").start(); }
    static void refresh(Context c) { try { draw(c); } catch (Throwable e) { android.util.Log.e("StremioOrigin", "[widget] " + e); } }

    private static String artUrl; private static Bitmap art;
    /* the picture cut to the widget's shape, round, dark at its foot for the words */
    private static Bitmap shaped(Bitmap src) { int W = 640, H = 320; Bitmap b = Bitmap.createBitmap(W, H, Bitmap.Config.ARGB_8888); Canvas cv = new Canvas(b); Paint p = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
        android.graphics.Path r = new android.graphics.Path(); r.addRoundRect(0, 0, W, H, 48, 48, android.graphics.Path.Direction.CW); cv.clipPath(r); cv.drawColor(0xFF1A1424);
        if (src != null) { float k = Math.max((float) W / src.getWidth(), (float) H / src.getHeight()), w = src.getWidth() * k, h = src.getHeight() * k; cv.drawBitmap(src, null, new android.graphics.RectF((W - w) / 2, (H - h) * 0.3f, (W + w) / 2, (H - h) * 0.3f + h), p); }
        p.setShader(new LinearGradient(0, H * 0.2f, 0, H, 0x00000000, 0xE6000000, Shader.TileMode.CLAMP)); cv.drawRect(0, 0, W, H, p); return b; }
    static synchronized void draw(Context c) {
        AppWidgetManager m = AppWidgetManager.getInstance(c); if (m == null) return; int[] ids = m.getAppWidgetIds(new ComponentName(c, NextWidget.class)); if (ids == null || ids.length == 0) return;
        JSONObject o = null; Calendar now = Calendar.getInstance(); JSONArray a = Alerts.read(c).optJSONArray("next");
        for (int i = 0; a != null && i < a.length() && o == null; i++) { JSONObject x = a.optJSONObject(i); if (x == null) continue; Calendar t = Calendar.getInstance(); t.setTimeInMillis((long) (x.optDouble("at") * 1000)); boolean today = t.get(Calendar.YEAR) == now.get(Calendar.YEAR) && t.get(Calendar.DAY_OF_YEAR) == now.get(Calendar.DAY_OF_YEAR); if (t.after(now) || (today && !x.optBoolean("timed"))) o = x; }
        RemoteViews v = new RemoteViews(c.getPackageName(), R.layout.next_widget);
        if (o == null) { v.setImageViewBitmap(R.id.art, shaped(null)); v.setTextViewText(R.id.top, "Pr\u00f3ximo epis\u00f3dio"); v.setTextViewText(R.id.name, "Nada marcado"); v.setTextViewText(R.id.line, "Abra o Lumen para atualizar"); v.setOnClickPendingIntent(R.id.root, PendingIntent.getActivity(c, 42, new Intent(c, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK), PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE)); }
        else { Calendar t = Calendar.getInstance(); t.setTimeInMillis((long) (o.optDouble("at") * 1000)); Calendar d = (Calendar) now.clone(); String day; Locale pt = new Locale("pt", "BR");
            if (same(d, t)) day = "hoje"; else { d.add(Calendar.DAY_OF_YEAR, 1); if (same(d, t)) day = "amanh\u00e3"; else day = new SimpleDateFormat("EEE, d 'de' MMM", pt).format(t.getTime()); } if (o.optBoolean("timed")) day += ", " + new SimpleDateFormat("HH:mm", pt).format(t.getTime());
            String u = o.optString("art"); if (art == null || !u.equals(artUrl)) { Bitmap b = Alerts.picture(u, 900); art = shaped(b); artUrl = b == null ? null : u; }
            v.setImageViewBitmap(R.id.art, art); v.setTextViewText(R.id.top, o.optBoolean("film") ? "Pr\u00f3xima estreia" : "Pr\u00f3ximo epis\u00f3dio"); v.setTextViewText(R.id.name, o.optString("name")); v.setTextViewText(R.id.line, o.optString("line").replaceFirst("^[^\u00b7]*\u00b7 ", "") + " \u00b7 " + day);
            v.setOnClickPendingIntent(R.id.root, Alerts.open(c, o, 43)); }
        for (int id : ids) m.updateAppWidget(id, v); }
    private static boolean same(Calendar a, Calendar b) { return a.get(Calendar.YEAR) == b.get(Calendar.YEAR) && a.get(Calendar.DAY_OF_YEAR) == b.get(Calendar.DAY_OF_YEAR); }
}
