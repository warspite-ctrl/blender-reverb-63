# Blender Reverb 63 - SPDX-License-Identifier: GPL-3.0-or-later
# DPF always tells the host "no tail" (VST3) or does not answer the question (AU), so a host that relies on
# it may cut the reverb off. This makes DPF report V63_TAIL_SECONDS. Applying it twice changes nothing.
function(v63_patch file marker old new)
    set(path "${CMAKE_CURRENT_SOURCE_DIR}/dpf/distrho/src/${file}")
    file(READ "${path}" src)
    string(FIND "${src}" "${marker}" done)
    if(NOT done EQUAL -1)
        return()
    endif()
    string(FIND "${src}" "${old}" pos)
    if(pos EQUAL -1)
        message(WARNING "DPF changed: tail patch for ${file} does not apply, the host will see no reverb tail")
        return()
    endif()
    string(REPLACE "${old}" "${new}" src "${src}")
    file(WRITE "${path}" "${src}")
endfunction()

v63_patch(DistrhoPluginVST3.cpp "V63_TAIL_SECONDS"
[[    uint32_t getTailSamples() const noexcept
    {
        return 0;]]
[[    uint32_t getTailSamples() const noexcept
    {
        return static_cast<uint32_t>(fPlugin.getSampleRate() * V63_TAIL_SECONDS);]])

v63_patch(DistrhoPluginAU.cpp "sizeof(Float64); // V63_TAIL_SECONDS"
[[        // unwanted properties
        case kAudioUnitProperty_CPULoad:]]
[[        case kAudioUnitProperty_TailTime:
            DISTRHO_SAFE_ASSERT_UINT_RETURN(inScope == kAudioUnitScope_Global, inScope, kAudioUnitErr_InvalidScope);
            DISTRHO_SAFE_ASSERT_UINT_RETURN(inElement == 0, inElement, kAudioUnitErr_InvalidElement);
            outDataSize = sizeof(Float64); // V63_TAIL_SECONDS
            outWritable = false;
            return noErr;

        // unwanted properties
        case kAudioUnitProperty_CPULoad:]])

v63_patch(DistrhoPluginAU.cpp "= V63_TAIL_SECONDS;"
[[        case kAudioUnitProperty_ClassInfo:
            *static_cast<CFPropertyListRef*>(outData) = retrieveClassInfo();]]
[[        case kAudioUnitProperty_TailTime:
            *static_cast<Float64*>(outData) = V63_TAIL_SECONDS;
            return noErr;

        case kAudioUnitProperty_ClassInfo:
            *static_cast<CFPropertyListRef*>(outData) = retrieveClassInfo();]])

v63_patch(DistrhoPluginAU.cpp "case kAudioUnitProperty_AudioChannelLayout:
        case kAudioUnitProperty_SupportedChannelLayoutTags:"
[[        case kAudioUnitProperty_AudioChannelLayout:
        case kAudioUnitProperty_TailTime:
        case kAudioUnitProperty_SupportedChannelLayoutTags:]]
[[        case kAudioUnitProperty_AudioChannelLayout:
        case kAudioUnitProperty_SupportedChannelLayoutTags:]])
