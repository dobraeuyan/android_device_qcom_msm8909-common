package org.lineageos.batteryhealth;

import android.animation.ValueAnimator;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.Shader;
import android.util.AttributeSet;
import android.view.View;
import android.view.animation.LinearInterpolator;

public class BatteryHealthIllustrationView extends View {

    private static final long LOOP_DURATION_MS = 6400L;
    private static final float STEADY_PROGRESS = 0.56f;

    private final Paint mFillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint mStrokePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path mClipPath = new Path();
    private final Path mWavePath = new Path();
    private final Path mGlyphPath = new Path();
    private final RectF mRect = new RectF();

    private int mHaloColor;
    private int mDeviceBezelColor;
    private int mDeviceInnerColor;
    private int mDeviceScreenColor;
    private int mSkeletonColor;
    private int mSkeletonStrongColor;
    private int mPillColor;
    private int mGoodColor;
    private int mGoodSoftColor;
    private int mFairColor;
    private int mFairSoftColor;
    private int mPoorColor;
    private int mPoorSoftColor;

    private float mHealthRatio = 0.88f;
    private float mProgress = STEADY_PROGRESS;
    private boolean mUserPaused = false;
    private boolean mHostResumed = false;
    private ValueAnimator mAnimator;

    public BatteryHealthIllustrationView(Context context) {
        this(context, null);
    }

    public BatteryHealthIllustrationView(Context context, AttributeSet attrs) {
        this(context, attrs, 0);
    }

    public BatteryHealthIllustrationView(Context context, AttributeSet attrs, int defStyleAttr) {
        super(context, attrs, defStyleAttr);
        initColors(context);
        mFillPaint.setStyle(Paint.Style.FILL);
        mStrokePaint.setStyle(Paint.Style.STROKE);
        mStrokePaint.setStrokeCap(Paint.Cap.ROUND);
        mStrokePaint.setStrokeJoin(Paint.Join.ROUND);
    }

    private void initColors(Context context) {
        mHaloColor = context.getColor(R.color.illust_halo);
        mDeviceBezelColor = context.getColor(R.color.illust_device_bezel);
        mDeviceInnerColor = context.getColor(R.color.illust_device_inner);
        mDeviceScreenColor = context.getColor(R.color.illust_device_screen);
        mSkeletonColor = context.getColor(R.color.illust_skeleton);
        mSkeletonStrongColor = context.getColor(R.color.illust_skeleton_strong);
        mPillColor = context.getColor(R.color.illust_pill);
        mGoodColor = context.getColor(R.color.illust_health_good);
        mGoodSoftColor = context.getColor(R.color.illust_health_good_soft);
        mFairColor = context.getColor(R.color.illust_health_fair);
        mFairSoftColor = context.getColor(R.color.illust_health_fair_soft);
        mPoorColor = context.getColor(R.color.illust_health_poor);
        mPoorSoftColor = context.getColor(R.color.illust_health_poor_soft);
    }

    public void setHealthRatio(float ratio) {
        float clamped = Math.max(0.12f, Math.min(1.0f, ratio));
        if (Math.abs(clamped - mHealthRatio) > 0.001f) {
            mHealthRatio = clamped;
            invalidate();
        }
    }

    public void setHostResumed(boolean resumed) {
        mHostResumed = resumed;
        updateAnimatorState();
    }

    public boolean togglePlayback() {
        mUserPaused = !mUserPaused;
        updateAnimatorState();
        return !mUserPaused;
    }

    public boolean isPaused() {
        return mUserPaused;
    }

    private void updateAnimatorState() {
        if (!ValueAnimator.areAnimatorsEnabled()) {
            stopAnimator();
            mProgress = STEADY_PROGRESS;
            invalidate();
            return;
        }
        if (isAttachedToWindow() && mHostResumed && !mUserPaused) {
            startAnimator();
        } else {
            pauseAnimator();
        }
    }

    private void startAnimator() {
        if (mAnimator == null) {
            mAnimator = ValueAnimator.ofFloat(0f, 1f);
            mAnimator.setDuration(LOOP_DURATION_MS);
            mAnimator.setRepeatCount(ValueAnimator.INFINITE);
            mAnimator.setRepeatMode(ValueAnimator.RESTART);
            mAnimator.setInterpolator(new LinearInterpolator());
            mAnimator.addUpdateListener(anim -> {
                mProgress = (float) anim.getAnimatedValue();
                invalidate();
            });
            mAnimator.start();
        } else if (mAnimator.isPaused()) {
            mAnimator.resume();
        } else if (!mAnimator.isRunning()) {
            mAnimator.start();
        }
    }

    private void pauseAnimator() {
        if (mAnimator != null && mAnimator.isRunning() && !mAnimator.isPaused()) {
            mAnimator.pause();
        }
    }

    private void stopAnimator() {
        if (mAnimator != null) {
            mAnimator.cancel();
            mAnimator = null;
        }
    }

    @Override
    protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        updateAnimatorState();
    }

    @Override
    protected void onDetachedFromWindow() {
        stopAnimator();
        super.onDetachedFromWindow();
    }

    @Override
    protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        int w = getWidth();
        int h = getHeight();
        if (w <= 0 || h <= 0) {
            return;
        }

        float scale = Math.min(w, h) / 240f;
        float tx = (w - 240f * scale) * 0.5f;
        float ty = (h - 240f * scale) * 0.5f;

        canvas.save();
        canvas.translate(tx, ty);
        canvas.scale(scale, scale);

        int primaryColor = resolvePrimaryColor();
        int softColor = resolveSoftColor();
        float t = mProgress;

        float fadeOut = 1f - easeInOut(segment(t, 0.86f, 1.0f));
        float fillFactor = easeOutCubic(segment(t, 0.04f, 0.30f)) * fadeOut;
        float barsFactor = easeOutCubic(segment(t, 0.22f, 0.44f)) * fadeOut;
        float badgePop = overshoot(segment(t, 0.32f, 0.48f)) * fadeOut;
        float glyphDraw = easeOutCubic(segment(t, 0.40f, 0.54f)) * fadeOut;
        float scanPhase = segment(t, 0.14f, 0.42f);

        float haloScale = 1f + 0.022f * (float) Math.sin(t * Math.PI * 2.0);
        mFillPaint.setColor(mHaloColor);
        canvas.drawCircle(120f, 122f, 88f * haloScale, mFillPaint);

        drawDeviceFrame(canvas);
        drawScreenHeader(canvas, softColor, primaryColor, fadeOut);
        drawBatteryPack(canvas, primaryColor, softColor, fillFactor, scanPhase, t);
        drawComparisonBars(canvas, primaryColor, barsFactor);
        drawHealthBadge(canvas, primaryColor, softColor, badgePop, glyphDraw, t);

        canvas.restore();
    }

    private void drawDeviceFrame(Canvas canvas) {
        mFillPaint.setColor(mDeviceBezelColor);
        mRect.set(171f, 74f, 174.5f, 90f);
        canvas.drawRoundRect(mRect, 1.8f, 1.8f, mFillPaint);
        mRect.set(171f, 100f, 174.5f, 126f);
        canvas.drawRoundRect(mRect, 1.8f, 1.8f, mFillPaint);

        mRect.set(66f, 20f, 172f, 220f);
        canvas.drawRoundRect(mRect, 15f, 15f, mFillPaint);

        mFillPaint.setColor(mDeviceInnerColor);
        mRect.set(69f, 23f, 169f, 217f);
        canvas.drawRoundRect(mRect, 12.5f, 12.5f, mFillPaint);

        mFillPaint.setColor(mDeviceScreenColor);
        mRect.set(72.5f, 26.5f, 165.5f, 213.5f);
        canvas.drawRoundRect(mRect, 10f, 10f, mFillPaint);

        mFillPaint.setColor(mPillColor);
        mRect.set(107f, 205.5f, 131f, 208f);
        canvas.drawRoundRect(mRect, 1.25f, 1.25f, mFillPaint);
    }

    private void drawScreenHeader(Canvas canvas, int softColor, int primaryColor, float fadeOut) {
        mFillPaint.setColor(blendAlpha(softColor, 0.7f + 0.3f * fadeOut));
        mRect.set(82f, 36f, 114f, 42.5f);
        canvas.drawRoundRect(mRect, 3.25f, 3.25f, mFillPaint);

        mFillPaint.setColor(blendAlpha(primaryColor, 0.35f + 0.65f * fadeOut));
        mRect.set(82f, 36f, 96f, 42.5f);
        canvas.drawRoundRect(mRect, 3.25f, 3.25f, mFillPaint);
    }

    private void drawBatteryPack(Canvas canvas, int primaryColor, int softColor,
            float fillFactor, float scanPhase, float t) {
        float left = 91f;
        float top = 58f;
        float right = 147f;
        float bottom = 140f;
        float corner = 8.5f;

        mFillPaint.setColor(mSkeletonStrongColor);
        mRect.set(109f, 52f, 129f, 58.5f);
        canvas.drawRoundRect(mRect, 3f, 3f, mFillPaint);

        mFillPaint.setColor(mSkeletonColor);
        mRect.set(left, top, right, bottom);
        canvas.drawRoundRect(mRect, corner, corner, mFillPaint);

        mClipPath.reset();
        mRect.set(left + 2.5f, top + 2.5f, right - 2.5f, bottom - 2.5f);
        mClipPath.addRoundRect(mRect, corner - 2f, corner - 2f, Path.Direction.CW);

        float innerTop = top + 2.5f;
        float innerBottom = bottom - 2.5f;
        float innerHeight = innerBottom - innerTop;
        float currentFill = mHealthRatio * fillFactor;

        canvas.save();
        canvas.clipPath(mClipPath);

        if (currentFill > 0.005f) {
            float fillY = innerBottom - innerHeight * currentFill;
            float waveAmp = currentFill > 0.96f ? 0.6f : 2.0f * (0.4f + 0.6f * fillFactor);
            float phase = (float) (t * Math.PI * 6.0);

            mWavePath.reset();
            mWavePath.moveTo(left, innerBottom + 4f);
            mWavePath.lineTo(left, fillY);
            for (float x = left; x <= right; x += 4f) {
                float norm = (x - left) / (right - left);
                float y = fillY + waveAmp * (float) Math.sin(norm * Math.PI * 2.0 + phase);
                mWavePath.lineTo(x, y);
            }
            mWavePath.lineTo(right, innerBottom + 4f);
            mWavePath.close();

            mFillPaint.setColor(softColor);
            canvas.drawPath(mWavePath, mFillPaint);

            mWavePath.reset();
            mWavePath.moveTo(left, innerBottom + 4f);
            mWavePath.lineTo(left, fillY + 1.5f);
            for (float x = left; x <= right; x += 4f) {
                float norm = (x - left) / (right - left);
                float y = fillY + 2.0f + waveAmp * 0.85f
                        * (float) Math.sin(norm * Math.PI * 2.0 - phase * 1.15f + 1.2f);
                mWavePath.lineTo(x, y);
            }
            mWavePath.lineTo(right, innerBottom + 4f);
            mWavePath.close();

            mFillPaint.setColor(primaryColor);
            canvas.drawPath(mWavePath, mFillPaint);
        }

        if (scanPhase > 0f && scanPhase < 1f) {
            float scanY = innerBottom - innerHeight * scanPhase;
            float bandAlpha = (float) Math.sin(scanPhase * Math.PI) * 0.42f;
            int centerColor = blendAlpha(mDeviceScreenColor, bandAlpha);
            int edgeColor = blendAlpha(mDeviceScreenColor, 0f);
            LinearGradient gradient = new LinearGradient(
                    0f, scanY - 12f, 0f, scanY + 12f,
                    new int[]{edgeColor, centerColor, edgeColor},
                    new float[]{0f, 0.5f, 1f},
                    Shader.TileMode.CLAMP);
            mFillPaint.setShader(gradient);
            canvas.drawRect(left, scanY - 12f, right, scanY + 12f, mFillPaint);
            mFillPaint.setShader(null);
        }

        canvas.restore();

        float targetLineY = innerBottom - innerHeight * mHealthRatio;
        if (mHealthRatio < 0.98f && fillFactor > 0.2f) {
            mStrokePaint.setColor(blendAlpha(mSkeletonStrongColor, 0.45f * fillFactor));
            mStrokePaint.setStrokeWidth(1.2f);
            canvas.drawLine(left + 6f, targetLineY, right - 6f, targetLineY, mStrokePaint);
        }
    }

    private void drawComparisonBars(Canvas canvas, int primaryColor, float barsFactor) {
        float barLeft = 82f;
        float barRight = 156f;
        float fullWidth = barRight - barLeft;

        mFillPaint.setColor(mSkeletonColor);
        mRect.set(barLeft, 155f, barRight, 161f);
        canvas.drawRoundRect(mRect, 3f, 3f, mFillPaint);

        mRect.set(barLeft, 167f, barRight, 173f);
        canvas.drawRoundRect(mRect, 3f, 3f, mFillPaint);

        float learnedWidth = Math.max(6f, fullWidth * mHealthRatio) * barsFactor;
        if (learnedWidth > 1f) {
            mFillPaint.setColor(primaryColor);
            mRect.set(barLeft, 167f, barLeft + learnedWidth, 173f);
            canvas.drawRoundRect(mRect, 3f, 3f, mFillPaint);
        }

        mFillPaint.setColor(mSkeletonColor);
        mRect.set(barLeft, 179f, barLeft + fullWidth * 0.58f, 184f);
        canvas.drawRoundRect(mRect, 2.5f, 2.5f, mFillPaint);
    }

    private void drawHealthBadge(Canvas canvas, int primaryColor, int softColor,
            float badgePop, float glyphDraw, float t) {
        if (badgePop <= 0.01f) {
            return;
        }
        float cx = 148f;
        float cy = 62f;
        float baseR = 13.5f;

        drawRipple(canvas, cx, cy, baseR, softColor, segment(t, 0.36f, 0.68f));
        drawRipple(canvas, cx, cy, baseR, softColor, segment(t, 0.58f, 0.86f));

        float radius = baseR * badgePop;
        mFillPaint.setColor(mDeviceScreenColor);
        canvas.drawCircle(cx, cy, radius + 2.2f, mFillPaint);

        mFillPaint.setColor(primaryColor);
        canvas.drawCircle(cx, cy, radius, mFillPaint);

        if (glyphDraw <= 0.01f) {
            return;
        }

        mStrokePaint.setColor(mDeviceScreenColor);
        mStrokePaint.setStrokeWidth(2.4f);

        if (mHealthRatio >= 0.70f) {
            float x1 = cx - 5.2f;
            float y1 = cy + 0.4f;
            float x2 = cx - 1.4f;
            float y2 = cy + 4.2f;
            float x3 = cx + 5.4f;
            float y3 = cy - 3.6f;

            mGlyphPath.reset();
            mGlyphPath.moveTo(x1, y1);
            if (glyphDraw <= 0.42f) {
                float p = glyphDraw / 0.42f;
                mGlyphPath.lineTo(lerp(x1, x2, p), lerp(y1, y2, p));
            } else {
                float p = (glyphDraw - 0.42f) / 0.58f;
                mGlyphPath.lineTo(x2, y2);
                mGlyphPath.lineTo(lerp(x2, x3, p), lerp(y2, y3, p));
            }
            canvas.drawPath(mGlyphPath, mStrokePaint);
        } else {
            float topY = cy - 4.8f;
            float midY = cy + 1.2f;
            canvas.drawLine(cx, topY, cx, lerp(topY, midY, glyphDraw), mStrokePaint);
            if (glyphDraw > 0.65f) {
                float dotAlpha = (glyphDraw - 0.65f) / 0.35f;
                mFillPaint.setColor(blendAlpha(mDeviceScreenColor, dotAlpha));
                canvas.drawCircle(cx, cy + 4.8f, 1.4f, mFillPaint);
            }
        }
    }

    private void drawRipple(Canvas canvas, float cx, float cy, float baseR,
            int color, float phase) {
        if (phase <= 0f || phase >= 1f) {
            return;
        }
        float eased = easeOutCubic(phase);
        float radius = baseR + 16f * eased;
        float alpha = (1f - eased) * 0.7f;
        mFillPaint.setColor(blendAlpha(color, alpha));
        canvas.drawCircle(cx, cy, radius, mFillPaint);
    }

    private int resolvePrimaryColor() {
        if (mHealthRatio >= 0.80f) {
            return mGoodColor;
        }
        if (mHealthRatio >= 0.70f) {
            return mFairColor;
        }
        return mPoorColor;
    }

    private int resolveSoftColor() {
        if (mHealthRatio >= 0.80f) {
            return mGoodSoftColor;
        }
        if (mHealthRatio >= 0.70f) {
            return mFairSoftColor;
        }
        return mPoorSoftColor;
    }

    private static int blendAlpha(int color, float factor) {
        int baseAlpha = (color >>> 24) & 0xFF;
        int alpha = Math.max(0, Math.min(255, Math.round(baseAlpha * factor)));
        return (color & 0x00FFFFFF) | (alpha << 24);
    }

    private static float segment(float t, float start, float end) {
        if (t <= start) {
            return 0f;
        }
        if (t >= end) {
            return 1f;
        }
        return (t - start) / (end - start);
    }

    private static float easeOutCubic(float x) {
        float inv = 1f - x;
        return 1f - inv * inv * inv;
    }

    private static float easeInOut(float x) {
        return x < 0.5f ? 2f * x * x : 1f - 2f * (1f - x) * (1f - x);
    }

    private static float overshoot(float x) {
        if (x <= 0f) {
            return 0f;
        }
        if (x >= 1f) {
            return 1f;
        }
        float t = x - 1f;
        float tension = 2.0f;
        return t * t * ((tension + 1f) * t + tension) + 1f;
    }

    private static float lerp(float a, float b, float t) {
        return a + (b - a) * t;
    }
}
