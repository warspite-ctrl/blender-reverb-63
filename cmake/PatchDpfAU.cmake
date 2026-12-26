# SPDX-License-Identifier: GPL-3.0-or-later
# Audio Unit fixes for DPF. Hosts such as Ardour and Harrison Mixbus render in place: they pass output buffers that
# are empty (no address, size 0), and their input callback hands over its own buffers instead of filling ours.
#  - DPF refused empty buffers because of their size, and the host then switched the plugin off.
#  - DPF kept the addresses the callback had put into its list, and wrote into memory of the host in the next cycle.
#  - The list of buffers was allocated 4 bytes too small, and the buffers started with random content.
# Applying this twice changes nothing.
set(DPF_AU_FILE "${DPF_DIR}/distrho/src/DistrhoPluginAU.cpp")
function(dpf_au_patch old new)
    file(READ "${DPF_AU_FILE}" src)
    string(FIND "${src}" "${new}" done)
    if(NOT done EQUAL -1)
        return()
    endif()
    string(FIND "${src}" "${old}" pos)
    if(pos EQUAL -1)
        message(FATAL_ERROR "DPF changed: the in-place patch for Audio Units does not apply: ${old}")
    endif()
    string(REPLACE "${old}" "${new}" src "${src}")
    file(WRITE "${DPF_AU_FILE}" "${src}")
endfunction()

dpf_au_patch(
[[                if (ioData->mBuffers[i].mDataByteSize != sizeof(float) * inFramesToProcess)]]
[[                // an empty buffer asks the plugin to provide one, its size says nothing
                if (ioData->mBuffers[i].mData == nullptr)
                    ioData->mBuffers[i].mDataByteSize = sizeof(float) * inFramesToProcess;
                else if (ioData->mBuffers[i].mDataByteSize != sizeof(float) * inFramesToProcess)]])

dpf_au_patch(
[[            AudioUnitRenderActionFlags rActionFlags = 0;
            AudioBufferList* const rData]]
[[            // the callback may replace the addresses in the list, keep ours
            constexpr const uint16_t kOwnBuffers = d_max(DISTRHO_PLUGIN_NUM_INPUTS, DISTRHO_PLUGIN_NUM_OUTPUTS);
            void* ownData[kOwnBuffers];
            for (uint16_t i = 0; i < kOwnBuffers; ++i)
                ownData[i] = fAudioBufferList->mBuffers[i].mData;

            AudioUnitRenderActionFlags rActionFlags = 0;
            AudioBufferList* const rData]])

dpf_au_patch(
[[                                                                inFramesToProcess,
                                                                rData);
]]
[[                                                                inFramesToProcess,
                                                                rData);

            const float* callbackData[kOwnBuffers];
            for (uint16_t i = 0; i < kOwnBuffers; ++i)
            {
                callbackData[i] = static_cast<const float*>(rData->mBuffers[i].mData);
                fAudioBufferList->mBuffers[i].mData = ownData[i];
            }
]])

dpf_au_patch(
[[                for (uint16_t i = 0; i < numInputs; ++i)
                    inputs[i] = static_cast<const float*>(fAudioBufferList->mBuffers[i].mData);

               #if DISTRHO_PLUGIN_NUM_OUTPUTS != 0
                for (uint16_t i = 0; i < numOutputs; ++i)
                    outputs[i] = static_cast<float*>(ioData->mBuffers[i].mData);
               #endif
            }
        }]]
[[                for (uint16_t i = 0; i < numInputs; ++i)
                    inputs[i] = callbackData[i];

               #if DISTRHO_PLUGIN_NUM_OUTPUTS != 0
                for (uint16_t i = 0; i < numOutputs; ++i)
                    outputs[i] = static_cast<float*>(ioData->mBuffers[i].mData);
               #endif
            }
        }]])

dpf_au_patch(
[[sizeof(uint32_t) + sizeof(AudioBuffer) * numBuffers]]
[[offsetof(AudioBufferList, mBuffers) + sizeof(AudioBuffer) * numBuffers]])

dpf_au_patch(
[[abl->mBuffers[i].mData = new float[bufferSize];]]
[[abl->mBuffers[i].mData = new float[bufferSize]();]])
