#include "unit_transfer.h"

double rads_to_deg_s(double rads)
{
    return rads * (180 / M_PI);
}
double deg_s_to_rads(double deg_s) 
{
    return deg_s * (M_PI / 180);
}
//convert radians to degrees
double rad_to_deg(double rad)
{
    return rad * (180 / M_PI);
}

//convert degrees to radians
double deg_to_rad(double deg)
{
    return deg * (M_PI / 180);
}

//rpm to rad/s
double rpm_to_rads(double rpm)
{
    return rpm * (2.0 * M_PI / 60.0);
}

//rad/s to rpm
double rads_to_rpm(double rads) 
{
    return rads * (60.0 / (2.0 * M_PI));
}

//convert rpm to °/s
double rpm_to_degs(double rpm)
{
    return rpm * (360.0/60.0);
}

//convert °/s to rpm
double degs_to_rpm(double degs)
{
    return degs * (60 / 360.0);
}