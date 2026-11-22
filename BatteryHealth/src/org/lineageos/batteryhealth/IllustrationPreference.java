package org.lineageos.batteryhealth;

import android.content.Context;
import android.preference.Preference;
import android.util.AttributeSet;
import android.view.View;
import android.widget.ImageView;

public class IllustrationPreference extends Preference {

    private BatteryHealthIllustrationView mIllustrationView;
    private ImageView mPlayButton;
    private float mHealthRatio = 0.88f;
    private boolean mHostResumed = false;

    public IllustrationPreference(Context context, AttributeSet attrs) {
        super(context, attrs);
        setLayoutResource(R.layout.battery_health_illustration);
        setSelectable(false);
    }

    @Override
    protected void onBindView(View view) {
        super.onBindView(view);
        View container = view.findViewById(R.id.battery_health_illustration_container);
        mIllustrationView = view.findViewById(R.id.battery_health_illustration_view);
        mPlayButton = view.findViewById(R.id.battery_health_play_button);
        if (mIllustrationView != null) {
            mIllustrationView.setHealthRatio(mHealthRatio);
            mIllustrationView.setHostResumed(mHostResumed);
            if (mPlayButton != null) {
                mPlayButton.setVisibility(
                        mIllustrationView.isPaused() ? View.VISIBLE : View.GONE);
            }
        }
        if (container != null && mIllustrationView != null) {
            container.setOnClickListener(v -> {
                boolean playing = mIllustrationView.togglePlayback();
                if (mPlayButton != null) {
                    mPlayButton.setVisibility(playing ? View.GONE : View.VISIBLE);
                }
            });
        }
    }

    public void setHealthRatio(float ratio) {
        mHealthRatio = ratio;
        if (mIllustrationView != null) {
            mIllustrationView.setHealthRatio(ratio);
        }
    }

    public void setHostResumed(boolean resumed) {
        mHostResumed = resumed;
        if (mIllustrationView != null) {
            mIllustrationView.setHostResumed(resumed);
            if (mPlayButton != null) {
                mPlayButton.setVisibility(
                        mIllustrationView.isPaused() ? View.VISIBLE : View.GONE);
            }
        }
    }
}
