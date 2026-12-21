/*
 * Changed by Pikapo for Android (https://github.com/Rina-nagi/pikapo), 2026-12-20:
 * NV12 full-range flag (getNv12FullRange / setNv12FullRange),
 * kept by clone().
 */

package com.serenegiant.usb;

import androidx.annotation.NonNull;

public class UVCParam implements Cloneable {

    /**
     * Preview size
     */
    private Size previewSize;
    /**
     * Enable some quirks to resolve specific issues
     */
    private int quirks;
    private boolean nv12FullRange;

    public UVCParam() {
    }

    public UVCParam(Size previewSize, int quirks) {
        this.previewSize = previewSize;
        this.quirks = quirks;
    }

    public Size getPreviewSize() {
        return previewSize;
    }

    public void setPreviewSize(Size previewSize) {
        this.previewSize = previewSize;
    }

    public int getQuirks() {
        return quirks;
    }

    public void setQuirks(int quirks) {
        this.quirks = quirks;
    }

    public boolean getNv12FullRange() {
        return nv12FullRange;
    }

    public void setNv12FullRange(boolean fullRange) {
        nv12FullRange = fullRange;
    }

    @NonNull
    @Override
    protected Object clone() {
        try {
            return super.clone();
        } catch (CloneNotSupportedException e) {
            UVCParam param = new UVCParam(previewSize, quirks);
            param.nv12FullRange = nv12FullRange;
            return param;
        }
    }
}
