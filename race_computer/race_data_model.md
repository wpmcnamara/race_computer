Race data model and distance accounting
 
 Ground truth is TIME, not distance.  The driver's objective is to match the published time for each leg, and by extension for the whole race.  Distances(published leg distance, expected drive distance, actual distance driven) are driver aids for pacing, not the thing being timed.

 Each leg is timed from its own start parameters.  At the start of every leg, the model assumes the distance driven matches the expected drive distance, so actual-vs-expected drift from prior legs is deliberately NOT reconciled. That delta cannot be made up elsewhere in the race, so it is not tracked as a running correction; Tracking of the actual race distance driven exists only for logging and interest.
 
 Because of this, the following quantities change definition at the moment the driver presses the start/stop button to complete a leg:
 
 Race Distance Complete: the sum of DEFINED drive distances of completed legs plus the ACTUAL distance driven of the current leg.  This matches the driver's single-leg view: where he is now vs. where he should be at this point in the current leg.

Race Distance Remaining:  switches from defined prior legs + actual current leg) mid-leg, to (defined drive distances) A discontinuity in the displayed value at the button press is inherent to the model and accepted.
 
 Race Average Speed and Race Time Delta:  likewise change basis at leg completion. Mid-leg values are pacing aids computed at GPS update; end-of-leg values are planning aids computed from defined distances and times.
 
 LegTime: measured from the internal Teensy 4.0 timer during an active leg, but from the GPS TIM-TM2 timestamps at leg completion.  The timer is driven by the GPS frequency output and so is locked to the same clock as the timestamps so there should be no skew.  Still the completion value is authoritative.

Editing a race leg.

Editing a race leg changes only the active leg information and any edit impact only the active leg pacing.  They do not change the race level pacing and are not saved to the SD card or otherwise persisted. Selecting a new leg, even the same leg as currently active will remove any changes, as will selecting rest all changes from the leg edit menu.
