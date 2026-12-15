
#if HSECLK_VAL == 27000000

//FOUT = 60 000 000 Hz  from 27 MHz HSE
#define PLL1_DIV_NDIV      (100)
#define PLL1_DIV_PREDIV    (1)
#define PLL1_DIV_RDIV      (2)
#define PLL1_DIV_DIV1A     (4)
#define PLL1_DIV_DIV1B     (2)
#define PLL1_FRAC          (1)
#define PLL1_MOD           (1)
#define PLL1_CFG_CP        (9)
#elif HSECLK_VAL == 16000000
/////////////// FIXME
//FOUT = 60 000 000 Hz  from 27 MHz HSE
#define PLL1_DIV_NDIV      (100)
#define PLL1_DIV_PREDIV    (1)
#define PLL1_DIV_RDIV      (2)
#define PLL1_DIV_DIV1A     (4)
#define PLL1_DIV_DIV1B     (2)
#define PLL1_FRAC          (1)
#define PLL1_MOD           (1)
#define PLL1_CFG_CP        (9)
#else 
#error "setup HSECLK_VAL & SYSTEM_FREQ"
#endif

#if HSECLK_VAL == 27000000 && SYSTEM_FREQ == 150000000
# define PLL0_DIV_NDIV      (100)
# define PLL0_DIV_PREDIV    (1)
# define PLL0_DIV_RDIV      (2)
# define PLL0_DIV_DIV1A     (1)
# define PLL0_DIV_DIV1B     (2)
# define PLL0_FRAC          (1)
# define PLL0_MOD           (1)
# define FLASH_LATENCY      (2)

#elif HSECLK_VAL == 27000000 && SYSTEM_FREQ == 180000000

# define PLL0_DIV_NDIV      (40)
# define PLL0_DIV_PREDIV    (1)
# define PLL0_DIV_RDIV      (1)
# define PLL0_DIV_DIV1A     (2)
# define PLL0_DIV_DIV1B     (0)
# define PLL0_FRAC          (1)
# define PLL0_MOD           (1)
# define FLASH_LATENCY      (5)

#elif HSECLK_VAL == 27000000 && SYSTEM_FREQ == 202500000

# define PLL0_DIV_NDIV      (75)
# define PLL0_DIV_PREDIV    (1)
# define PLL0_DIV_RDIV      (1)
# define PLL0_DIV_DIV1A     (4)
# define PLL0_DIV_DIV1B     (0)
# define PLL0_FRAC          (1)
# define PLL0_MOD           (1)
# define FLASH_LATENCY      (5)


/* HSECLK_VAL == 27000000 */

#elif HSECLK_VAL == 16000000 && SYSTEM_FREQ == 204000000

# define PLL0_DIV_NDIV      (102)
# define PLL0_DIV_PREDIV    (1)
# define PLL0_DIV_RDIV      (1)
# define PLL0_DIV_DIV1A     (1)
# define PLL0_DIV_DIV1B     (1)
# define PLL0_FRAC          (1)
# define PLL0_MOD           (1)
// # define PLL0_CFG_CP        (9)
# define FLASH_LATENCY      (5)

/*  SYSTEM_FREQ == 204000000  */
/* HSECLK_VAL == 16000000  */
#else 
#error "setup HSECLK_VAL & SYSTEM_FREQ"
#endif /* HSECLK_VAL == */
