/* src/mgga_x_augpc.c — AUGPC meta-GGA (prototype that returns tau_augpc as zk)
   This file is intentionally self-contained (no Maple2C). */

#include "config.h"
#include "util.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846264338327950288419
#endif

static inline double sqr(double x){ return x*x; }
static inline double kF(double n){
  return (n>0.0) ? cbrt(3.0*M_PI*M_PI*n) : 0.0;
}

/* ---------- PC interpolation: theta(z), dtheta/dz ----------
   pars[0] = z0 (center)
   pars[1] = k  (steepness)
   logistic: theta = 1/(1 + exp(-k*(z - z0))),
             dtheta/dz = k * theta * (1 - theta)
*/
static inline void pc_interpolation(const double pars[2], double z,
                                    double *theta, double *dtheta_dz)
{
  const double z0 = pars[0];
  const double k  = pars[1];
  const double x  = k*(z - z0);
  if(x > 40.0){ *theta = 1.0; *dtheta_dz = 0.0; return; }
  if(x < -40.0){ *theta = 0.0; *dtheta_dz = 0.0; return; }
  const double e = exp(-x);
  *theta = 1.0/(1.0 + e);
  *dtheta_dz = k * (*theta) * (1.0 - (*theta));
}

/* ===================== varPC ===================== */
static void varpc_tau_unp(double varpc_par,
                          double n, double gn, double ln,
                          double *tau, double *dtdn, double *dtdgn, double *dtdln)
{
  if(n <= 1e-30){ *tau=0.0; *dtdn=0.0; *dtdgn=0.0; *dtdln=0.0; return; }

  double kf   = kF(n);
  double t0   = 0.3 * kf*kf;
  double tau0 = t0 * n;

  double denom = 2.0*kf*n;
  double p = 0.0, q = 0.0;
  if(denom > 1e-30) p = sqr(gn/denom);
  if(kf > 1e-30)    q = ln/(4.0*sqr(kf)*n);

  double ftw = 5.0*p/3.0;
  double ft2 = 5.0*p/27.0 + 20.0*q/9.0;
  double ft4 = 8.0*sqr(q)/81.0 - p*q/9.0 + 8.0*sqr(p)/243.0;

  double freg  = sqrt(1.0 + sqr( ft4/(1.0 + ftw) ));
  double ftge4 = (1.0 + ft2 + ft4)/freg;
  double z     = ftge4 - ftw;

  double theta = 0.0, d_theta_dq = 0.0;
  if(q <= varpc_par && q > 0.0){
    double r = q/varpc_par;
    theta = 3.0*r*r - 2.0*r*r*r;
    d_theta_dq = 6.0*q/(varpc_par*varpc_par) - 6.0*q*q/(varpc_par*varpc_par*varpc_par);
  }else if(q >= varpc_par){
    theta = 1.0;
    d_theta_dq = 0.0;
  }

  double ft = ftw + z*theta;
  *tau = ft * tau0;

  double d_tau0_dn = sqr(kf)/2.0;

  double d_ftw_dp = 5.0/3.0;
  double d_ft2_dp = 5.0/27.0;
  double d_ft2_dq = 20.0/9.0;

  double d_ft4_dp = -q/9.0 + 16.0*p/243.0;
  double d_ft4_dq = 16.0*q/81.0 - p/9.0;

  double one_plus_ftw = 1.0 + ftw;
  double d_freg_dp = (ft4*(d_ft4_dp*one_plus_ftw - ft4*d_ftw_dp))
                     /(freg*pow(one_plus_ftw,3.0));
  double d_freg_dq = (ft4*d_ft4_dq)/(freg*sqr(one_plus_ftw));

  double d_ftge4_dp = (d_ft2_dp + d_ft4_dp - ftge4*d_freg_dp)/freg;
  double d_ftge4_dq = (d_ft2_dq + d_ft4_dq - ftge4*d_freg_dq)/freg;

  double d_z_dp = d_ftge4_dp - d_ftw_dp;
  double d_z_dq = d_ftge4_dq;

  double d_ft_dp = d_ftw_dp + theta * d_z_dp;
  double d_ft_dq = theta * d_z_dq + z * d_theta_dq;

  *dtdn  = ft*d_tau0_dn - t0/3.0*( 8.0*p*d_ft_dp + 5.0*q*d_ft_dq );
  *dtdgn = 0.15 * gn/n * d_ft_dp; /* 3/20 */
  *dtdln = 0.075 * d_ft_dq;       /* 3/40 */
}

/* ===================== PC ===================== */
static void pc_tau_unp(const double pars[2],
                       double n, double gn, double ln,
                       double *tau, double *dtdn, double *dtdgn, double *dtdln)
{
  if(n <= 1e-30){ *tau=0.0; *dtdn=0.0; *dtdgn=0.0; *dtdln=0.0; return; }

  double kf   = kF(n);
  double t0   = 0.3 * kf*kf;
  double tau0 = t0 * n;

  double denom = 2.0*kf*n;
  double p = 0.0, q = 0.0;
  if(denom > 1e-30) p = sqr(gn/denom);
  if(kf > 1e-30)    q = ln/(4.0*sqr(kf)*n);

  double ftw = 5.0*p/3.0;
  double ft2 = 5.0*p/27.0 + 20.0*q/9.0;
  double ft4 = 8.0*sqr(q)/81.0 - p*q/9.0 + 8.0*sqr(p)/243.0;

  double freg  = sqrt(1.0 + sqr( ft4/(1.0 + ftw) ));
  double ftge4 = (1.0 + ft2 + ft4)/freg;
  double z     = ftge4 - ftw;

  double theta=0.0, d_theta_dz=0.0;
  pc_interpolation(pars, z, &theta, &d_theta_dz);

  double ft = ftw + z*theta;
  *tau = ft * tau0;

  double d_tau0_dn = sqr(kf)/2.0;

  double d_ftw_dp = 5.0/3.0;
  double d_ft2_dp = 5.0/27.0;
  double d_ft2_dq = 20.0/9.0;

  double d_ft4_dp = -q/9.0 + 16.0*p/243.0;
  double d_ft4_dq = 16.0*q/81.0 - p/9.0;

  double one_plus_ftw = 1.0 + ftw;
  double d_freg_dp = (ft4*(d_ft4_dp*one_plus_ftw - ft4*d_ftw_dp))
                     /(freg*pow(one_plus_ftw,3.0));
  double d_freg_dq = (ft4*d_ft4_dq)/(freg*sqr(one_plus_ftw));

  double d_ftge4_dp = (d_ft2_dp + d_ft4_dp - ftge4*d_freg_dp)/freg;
  double d_ftge4_dq = (d_ft2_dq + d_ft4_dq - ftge4*d_freg_dq)/freg;

  double d_z_dp = d_ftge4_dp - d_ftw_dp;
  double d_z_dq = d_ftge4_dq;

  double d_ft_dp = d_ftw_dp + (d_theta_dz*z + theta)*d_z_dp;
  double d_ft_dq =               (d_theta_dz*z + theta)*d_z_dq;

  *dtdn  = ft*d_tau0_dn - t0/3.0*( 8.0*p*d_ft_dp + 5.0*q*d_ft_dq );
  *dtdgn = 0.15 * gn/n * d_ft_dp;
  *dtdln = 0.075 * d_ft_dq;
}

/* ===================== AUGPC mix ===================== */
static void augpc_tau_unp(double augpc_par,
                          const double pc_pars[2], double varpc_par,
                          double n, double gn, double ln,
                          double *tau, double *dtdn, double *dtdgn, double *dtdln)
{
  double tau_pc=0, dn_pc=0, dg_pc=0, dl_pc=0;
  double tau_vp=0, dn_vp=0, dg_vp=0, dl_vp=0;

  /* spin-unpolarized convention in VASP impl: feed (2n,2|∇n|,2∇²n), then *0.5 back */
  pc_tau_unp   (pc_pars,  2.0*n, 2.0*gn, 2.0*ln, &tau_pc, &dn_pc, &dg_pc, &dl_pc);
  tau_pc *= 0.5; dn_pc *= 0.5; dg_pc *= 0.5; dl_pc *= 0.5;

  varpc_tau_unp(varpc_par, 2.0*n, 2.0*gn, 2.0*ln, &tau_vp, &dn_vp, &dg_vp, &dl_vp);
  tau_vp *= 0.5; dn_vp *= 0.5; dg_vp *= 0.5; dl_vp *= 0.5;

  *tau  = augpc_par * tau_pc  + (1.0 - augpc_par) * tau_vp;
  *dtdn = augpc_par * dn_pc   + (1.0 - augpc_par) * dn_vp;
  *dtdgn= augpc_par * dg_pc   + (1.0 - augpc_par) * dg_vp;
  *dtdln= augpc_par * dl_pc   + (1.0 - augpc_par) * dl_vp;
}

/* ===================== libxc MGGA callback ===================== */
static void
mgga_xc_augpc_func(const xc_func_type *p, int np,
                   const double *rho,
                   const double *sigma,
                   const double *lapl,
                   const double *tau_in,
                   double *zk, double *vrho,
                   double *vsigma, double *vlapl, double *vtau)
{
  (void)p; (void)tau_in;
  const double augpc_par = 12.0/17.0;       /* choose your mixing */
  const double pc_pars[2] = {0.5389, 3.0};  /* original PC parameters */
  const double varpc_par  = 0.60;           /* varPC cutoff */

  for(int i=0;i<np;i++){
    const double n  = rho[i];
    const double sig= sigma ? sigma[i] : 0.0;
    const double ln = lapl  ? lapl[i]  : 0.0;
    const double gn = (sig>0.0) ? sqrt(sig) : 0.0;

    double tauA=0.0, dtn=0.0, dtg=0.0, dtl=0.0;
    augpc_tau_unp(augpc_par, pc_pars, varpc_par, n, gn, ln, &tauA, &dtn, &dtg, &dtl);

    /* prototype: return tau_augpc as zk; derivatives follow through */
    zk[i]   = tauA;
    vrho[i] = dtn;

    if(vsigma){
      if(sig > 0.0){
        const double gn_safe = (gn>1e-30) ? gn : 1e-30;
        vsigma[i] = dtg / (2.0 * gn_safe);
      }else{
        vsigma[i] = 0.0;
      }
    }

    if(vlapl) vlapl[i] = dtl;
    if(vtau)  vtau[i]  = 0.0;  /* not using external KS-τ here */
  }
}

/* ===================== Registration ===================== */
#define XC_MGGA_XC_AUGPC  9998
static const xc_mgga_funcs_variants mgga_xc_augpc_funcs = {
  mgga_xc_augpc_func,  /* 普通 case */
  NULL,                /* spin-polarized variant (可选，没实现的话就 NULL) */
  NULL,                /* 其他扩展接口 */
};

#ifdef __cplusplus
extern "C"
#endif
const xc_func_info_type xc_func_info_mgga_xc_augpc = {
  /* number  */ XC_MGGA_XC_AUGPC,
  /* kind    */ XC_EXCHANGE_CORRELATION,
  /* name    */ "AUGPC meta-GGA (prototype: returns tau_augpc as zk)",
  /* family  */ XC_FAMILY_MGGA,
  /* refs    */ {NULL, NULL, NULL, NULL, NULL},
  /* flags   */ XC_FLAGS_3D | XC_FLAGS_HAVE_EXC | XC_FLAGS_HAVE_VXC ,
  /* accuracy*/ 1e-15,
  /* params  */ {0, NULL, NULL, NULL, NULL},
  /* init    */ NULL, /* end */ NULL,
  /* lda/gga */ NULL, NULL,
  /* mgga    */ &mgga_xc_augpc_func
};
