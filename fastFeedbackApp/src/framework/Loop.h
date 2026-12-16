/* 
 * File:   Loop.h
 * Author: lpiccoli
 *
 * Created on June 7, 2010, 3:29 PM
 */

#ifndef _LOOP_H
#define	_LOOP_H

#include <string>
#include <epicsTime.h>
#include "Pattern.h"
#include "PatternMask.h"
#include "LoopConfiguration.h"
#include "Algorithm.h"
#include "CommunicationChannel.h"
#include "Defs.h"
#include "TimeUtil.h"

class LoopTest;

FF_NAMESPACE_START

/**
 * The Loop coordinates the feedback calculation for a specific pattern mask.
 * For the majority of feedback loops there will be only one Loop. Feedbacks
 * that use multiple pattern masks use multiple Loops.
 *
 * Loops are invoked by a LoopThread when a PATTERN_EVENT and its related
 * MEASUREMENT_EVENT have been received and checked.
 *
 * @author L.Piccoli
 */
class Loop {
public:
    Loop(LoopConfiguration *configuration, PatternMask patternMask,
            Algorithm *algorithm);
    Loop(LoopConfiguration *configuration, PatternMask patternMask);

    virtual ~Loop();

    int calculate(Pattern pattern);

    PatternMask getPatternMask() {
        return _patternMask;
    };

    void setPatternMask(PatternMask patternMask) {
        _patternMask = patternMask;
    };
    int reconfigure(PatternMask patternMask);
    int resetActuators();
    int resetActuatorOffsets();
    int resetAlgorithm();
    void show();
    void showDebug();
    int setFeedbackDevices(bool measurements, bool actuators);
    void disconnectDevices();
    void checkFcom();
    void checkStallTimeout();

    friend class LoopTest;

private:
    int configureAlgorithm();
    int setDevices(bool skip = false);
    int checkTmit(Pattern &pattern);
    int checkMeasurementStatus(epicsUInt32 patternPulseId);
    void discardLatestMeasurements();
    void resetMeasurements();

    template<class DeviceMap, class DeviceMapIterator,
    class DeviceSet, class DeviceSetIterator>
      int selectUsedDevices(DeviceSet &deviceSet, DeviceMap &deviceMap,
			    CommunicationChannel::AccessType accessType, long maxDevices);

    template<class DeviceSet, class DeviceSetIterator>
      int configureUsedDevices(DeviceSet &deviceSet,
			       CommunicationChannel::AccessType accessType);

    template<class DeviceSet, class DeviceSetIterator>
      int clearUsedDevices(DeviceSet &deviceSet);

    template<class Device, class DeviceSet, class DeviceSetIterator>
      void setGroupLimit(DeviceSet &deviceSet);

    void setActuatorsReference();

    /**
     * Reasons a beam cycle in ENABLE mode ended without any actuator being
     * written. These paths used to fail silently (no STATUSSTR message).
     */
    enum StallReason {
        STALL_LOOP_BEHIND = 0,     // pending events -> writes skipped
        STALL_MEAS_STATUS,         // measurement status/pulse id mismatch
        STALL_ACT_PULSE_MISMATCH,  // actuator pulse id mismatch
        STALL_NOTHING_TO_WRITE,    // no actuator had a SET value (states unused)
        STALL_WRITE_FAILED,        // value pending but channel write failed
        STALL_ALGO_ERROR,          // algorithm failed (limits, exception...)
        STALL_REASON_COUNT
    };

    /** How a stall ended */
    enum StallEnd {
        STALL_END_WRITES_RESUMED = 0,
        STALL_END_BEAM_LOST,       // beam cycles showed no beam / no valid meas.
        STALL_END_NO_CYCLES,       // no beam cycles received at all (ambiguous)
        STALL_END_COMPUTE,         // MODE set to COMPUTE
        STALL_END_OFF,             // STATE set to OFF
        STALL_END_RECONFIGURED
    };

    /** Max number of states whose worst error is tracked during a stall */
    static const int MAX_STALL_STATES = 10;

    void noteStalledCycle(StallReason reason);
    void noteActuatorWrite(const epicsTimeStamp &now);
    void resetStallWatch();
    void closeStall(StallEnd how, const epicsTimeStamp &now);
    void endStallRun(StallEnd how, const epicsTimeStamp &now);
    void noteNoBeamCycle();
    void foldStateErrors();
    std::string formatStateErrors();
    void setStallActive(bool active);
    std::string formatStallReasons();
    std::string stallLabel();

    /**
     * This is the configuration for the Loop. It is shared among the Loops
     * of the same LoopThread, in case of multiple pattern masks
     */
    LoopConfiguration *_configuration;

    /** Pattern mask related to this Loop */
    PatternMask _patternMask;

    /** Algorithm used to calculate the feedback */
    Algorithm *_algorithm;

    /** Set of measurement devices used by this loop */
    MeasurementSet _measurements;

    /** Set of actuators used by this loop */
    //    ActuatorSet *_actuators;
    ActuatorSet _actuators;

    /** Set of states used by this loop */
    //    StateSet *_states;
    StateSet _states;

    /** Count of how many times calculate() has been called successfully */
    unsigned long _calculateCount;

    /** Count of how many times calculate() has been called unsuccessfully */
    unsigned long _calculateFailCount;

    /** Count of how many times calculate() failed to set devices */
    unsigned long _deviceFailCount;

    /**
     * Count of how many times at least one calculated actuators is outside
     * the limits
     */
    unsigned long _actuatorsOutsideLimitsCount;

    /** Count of how many times at least one measurement is outside the limits */
    unsigned long _measurementsOutsideLimitsCount;

    /** Count number of times actuators were *not* set -> MODE == Compute */
    unsigned long _actuatorsSkipCount;

    /** Count the number of cycles skiped because of low TMIT */
    unsigned long _lowTmitCount;

    /** Count number of cycles with PulseId mismatches */
    unsigned long _pulseIdMismatchCount;

    unsigned long _ncMeasBadStatus;
    unsigned long _scMeasBadStatus;

    /** Count number of PulseId between the current pattern and the actuator PulseId */
    unsigned long _actuatorMismatchCount;

    /** Statistics about the time consumed by the Loop->calculate() operation */
    TimeAverage _calculatePrepStats;
    TimeAverage _tmitCheckStats;
    TimeAverage _measCheckStats;
    TimeAverage _calculateStats;
    TimeAverage _calculateFailStats;

    /** Skip TMIT check - if measurements are coming from files */
    bool _skipTmit;

    /**
     * Indicates if calculate() is being called for the first time. In that case
     * the MeasurementDevices have stale read values discarded. This is to insure
     * calculate() starts reading the latest available measurements.
     */
    bool _firstPass;

    /**
     * Defines whether the last loop calculation had beam or not (pockcel_perm
     * present).
     */
    bool _previousHadBeam;

    char _timeString[256];
    epicsTimeStamp _lastActuatorTimestamp;

    /** Time of the last cycle that actually wrote at least one actuator */
    epicsTimeStamp _lastWriteTime;

    /** Start of the current run of consecutive stalled cycles (0 = none) */
    epicsTimeStamp _stallStart;

    /** Time of the most recent stalled cycle */
    epicsTimeStamp _lastStallCycle;

    /** Time the last stall message was posted (0 = not reported) */
    epicsTimeStamp _lastStallReport;

    /** Stalled cycles per reason since the current stall started */
    unsigned long _stallCounts[STALL_REASON_COUNT];

    /** True while the current stall has passed STALL_TIMEOUT (reported) */
    bool _stallActive;

    /** True if the start of the current stall was written to the IOC log */
    bool _stallLogged;

    /** Stalls not written to the IOC log because of the rate limit */
    unsigned long _suppressedStalls;

    /** Time the last stall start was written to the IOC log (0 = never) */
    epicsTimeStamp _lastStallLogTime;

    /** First no-beam cycle seen while the current stall is open (0 = none) */
    epicsTimeStamp _beamGoneSince;

    /** True if the algorithm computed the states in the current cycle */
    bool _statesFresh;

    /** Worst |state error| seen during the current stall, per state S1..Sn */
    double _stallMaxErr[MAX_STALL_STATES];

    /** Time the last "stalled, then beam lost" line was logged (0 = never) */
    epicsTimeStamp _lastBeamLossLogTime;

    /** "stalled, then beam lost" lines not logged because of rate limit */
    unsigned long _suppressedBeamLoss;
};

FF_NAMESPACE_END

#endif	/* _LOOP_H */

