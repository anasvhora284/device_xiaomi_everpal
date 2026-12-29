/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * libsource (IMS video call source) was built when IGraphicBufferConsumer was
 * still an IInterface, with RefBase as a virtual base, and before BufferItem
 * grew. Every call ends with vtservice releasing the consumer through a vtable
 * offset that no longer exists, which crashes it.
 *
 * Give the blob the consumer interface and the buffer item it was built for.
 * extract-files.py renames its three imports to the symbols below.
 */

#include <gui/BufferItem.h>
#include <gui/BufferQueue.h>
#include <gui/IConsumerListener.h>
#include <gui/IGraphicBufferConsumer.h>
#include <gui/IGraphicBufferProducer.h>
#include <ui/Fence.h>
#include <ui/FenceTime.h>
#include <ui/GraphicBuffer.h>
#include <ui/Rect.h>
#include <utils/String8.h>

#include <cstddef>
#include <memory>

namespace android {

// Replaces BufferItem inside the blob, which reads the fields directly.
class LegacyItem {
  public:
    LegacyItem();
    ~LegacyItem();

    void set(const BufferItem& item);

    sp<GraphicBuffer> mGraphicBuffer;
    sp<Fence> mFence;
    std::shared_ptr<FenceTime> mFenceTime;
    Rect mCrop;
    uint32_t mTransform = 0;
    uint32_t mScalingMode = 0;
    int64_t mTimestamp = 0;
    bool mIsAutoTimestamp = false;
    int32_t mDataSpace = 0;
    uint8_t mHdrMetadata[0x50] = {};  // not used by the blob
    uint64_t mFrameNumber = 0;
    int mSlot = BufferItem::INVALID_BUFFER_SLOT;
    uint8_t mUnused[0x7c] = {};  // not used by the blob
};

static_assert(offsetof(LegacyItem, mFence) == 0x08);
static_assert(offsetof(LegacyItem, mTimestamp) == 0x38);
static_assert(offsetof(LegacyItem, mDataSpace) == 0x44);
static_assert(offsetof(LegacyItem, mFrameNumber) == 0x98);
static_assert(offsetof(LegacyItem, mSlot) == 0xa0);
static_assert(sizeof(LegacyItem) == 0x120);

LegacyItem::LegacyItem() = default;
LegacyItem::~LegacyItem() = default;

void LegacyItem::set(const BufferItem& item) {
    mGraphicBuffer = item.mGraphicBuffer;
    mFence = item.mFence;
    mFenceTime = item.mFenceTime;
    mCrop = item.mCrop;
    mTransform = item.mTransform;
    mScalingMode = item.mScalingMode;
    mTimestamp = item.mTimestamp;
    mIsAutoTimestamp = item.mIsAutoTimestamp;
    mDataSpace = static_cast<int32_t>(item.mDataSpace);
    mFrameNumber = item.mFrameNumber;
    mSlot = item.mSlot;
}

// The order of the virtual functions is the ABI. Do not change it.
class LegacyConsumer : public virtual RefBase {
  public:
    explicit LegacyConsumer(const sp<IGraphicBufferConsumer>& consumer) : mConsumer(consumer) {}

    virtual ~LegacyConsumer() {}
    virtual void* onAsBinder() { return nullptr; }
    virtual const void* getInterfaceDescriptor() const { return nullptr; }

    virtual status_t acquireBuffer(LegacyItem* buffer, nsecs_t presentWhen,
                                   uint64_t maxFrameNumber) {
        BufferItem item;
        status_t err = mConsumer->acquireBuffer(&item, presentWhen, maxFrameNumber);
        if (err == NO_ERROR) buffer->set(item);
        return err;
    }
    virtual status_t detachBuffer(int slot) { return mConsumer->detachBuffer(slot); }
    virtual status_t attachBuffer(int* outSlot, const sp<GraphicBuffer>& buffer) {
        return mConsumer->attachBuffer(outSlot, buffer);
    }
    virtual status_t releaseBuffer(int slot, uint64_t frameNumber, void* /* display */,
                                   void* /* eglFence */, const sp<Fence>& releaseFence) {
        return mConsumer->releaseBuffer(slot, frameNumber, releaseFence);
    }
    virtual status_t consumerConnect(const sp<IConsumerListener>& consumer, bool controlledByApp) {
        return mConsumer->consumerConnect(consumer, controlledByApp);
    }
    virtual status_t consumerDisconnect() { return mConsumer->consumerDisconnect(); }
    virtual status_t getReleasedBuffers(uint64_t* slotMask) {
        return mConsumer->getReleasedBuffers(slotMask);
    }
    virtual status_t setDefaultBufferSize(uint32_t w, uint32_t h) {
        return mConsumer->setDefaultBufferSize(w, h);
    }
    virtual status_t setMaxBufferCount(int count) { return mConsumer->setMaxBufferCount(count); }
    virtual status_t setMaxAcquiredBufferCount(int count) {
        return mConsumer->setMaxAcquiredBufferCount(count);
    }
    virtual status_t setConsumerName(const String8& name) {
        return mConsumer->setConsumerName(name);
    }
    virtual status_t setDefaultBufferFormat(PixelFormat format) {
        return mConsumer->setDefaultBufferFormat(format);
    }
    virtual status_t setDefaultBufferDataSpace(android_dataspace dataSpace) {
        return mConsumer->setDefaultBufferDataSpace(dataSpace);
    }
    virtual status_t setConsumerUsageBits(uint64_t usage) {
        return mConsumer->setConsumerUsageBits(usage);
    }
    // libsource calls nothing after this one

  private:
    const sp<IGraphicBufferConsumer> mConsumer;
};

void createLegacyBufferQueue(sp<IGraphicBufferProducer>* outProducer,
                             sp<LegacyConsumer>* outConsumer, bool consumerIsSurfaceFlinger)
        __asm__("_ZN7android11BufferQueue17legacyBufferQueueEPNS_2spINS_22IGraphicBufferProducerEEE"
                "PNS1_INS_22IGraphicBufferConsumerEEEb");

void createLegacyBufferQueue(sp<IGraphicBufferProducer>* outProducer,
                             sp<LegacyConsumer>* outConsumer, bool consumerIsSurfaceFlinger) {
    sp<IGraphicBufferConsumer> consumer;
    BufferQueue::createBufferQueue(outProducer, &consumer, consumerIsSurfaceFlinger);
    *outConsumer = sp<LegacyConsumer>::make(consumer);
}

}  // namespace android
