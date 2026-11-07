#pragma once
/* Aurora QuickNES mapper 176 vN2 candidate: submappers 0..5.
 * Derived from NESdev iNES Mapper 176 register documentation and
 * negativeExponent/libretro-fceumm_next src/mappers/mapper176.c.
 * Existing vN53 implementation remains untouched for rollback.
 * GPL-compatible modification; experimental until PS2 ROM tests.
 */
#include "mapper004.hpp"
#include <stdint.h>
#include <string.h>

class AuroraVn216Mapper176 : public Mapper004 {
    struct Ext {
        uint8_t fk[8];        // Outer-bank regs, 4 on ordinary boards, 8 on JX9003B
        uint8_t extra[4];     // MMC3 extended regs 8,9,10,11
        uint8_t latch;        // CNROM/UNROM last ROM-space write
        uint8_t reg4800;      // HST-162 high PRG address
        uint8_t wramctl;      // A001 register
        uint8_t ext_mirror;   // A000 register
        uint8_t dip;          // Physical address pad 0..7
        uint8_t dip_auto;     // Enable pad rotation on next soft reset
        uint8_t first5;       // Await first significant $5xxx write
    } ext;

    unsigned variant() const {
        const unsigned sm = (unsigned)cart().submapper_code();
        if (cart().nes2_header()) return sm;
        if (sm) return sm;
        const long p = cart().prg_size(), c = cart().chr_size();
        if (cart().has_battery_ram() || (p >= 0x800000L && c == 0)) return 2;
        if (p == 0x400000L && c == 0) return 3;
        if ((p == 0x100000L && c == 0x100000L) ||
            (p == 0x40000L && c == 0x20000L) ||
            (p == 0x20000L && c == 0x10000L)) return 1;
        return 0;
    }
    unsigned pmode() const { return ext.fk[0] & 7U; }
    bool extended() const {
        unsigned sm = variant();
        return (sm == 1 || sm == 2) && (ext.fk[3] & 2U);
    }
    bool fs_extended_wram() const {
        return variant() == 2 && (ext.wramctl & 0x20U);
    }
    bool outer_enabled() const {
        return !fs_extended_wram() || (ext.wramctl & 0x40U);
    }
    unsigned reg(unsigned i) const {
        return (i < 8U) ? (unsigned)banks[i] :
               (i < 12U ? (unsigned)ext.extra[i - 8U] : 0U);
    }
    void map_prg8(unsigned addr, unsigned bank) {
        set_prg_bank((nes_addr_t)addr, bank_8k, (int)bank);
    }
    virtual void update_prg_banks() {
        static const unsigned mask_lut[8] = {0x3f,0x1f,0x0f,0,0,0,0x7f,0xff};
        const unsigned sm = variant(), pm = pmode();
        unsigned mask = mask_lut[pm];
        unsigned base = ext.fk[1] & 0x7fU;
        if ((sm == 1 || sm == 3) && (pm == 0U || extended())) mask = 0xff;
        if (sm == 2) {
            base |= ((unsigned(ext.fk[0]) << 4) & 0x80U) |
                    ((unsigned(ext.fk[0]) << 1) & 0x100U) |
                    ((unsigned(ext.fk[2]) << 3) & 0x600U) |
                    ((unsigned(ext.fk[2]) << 6) & 0x800U);
        } else if (sm == 3) base |= unsigned(ext.fk[5]) << 7;
        else if (sm == 4) base |= unsigned(ext.fk[2]) & 0x80U;
        else if (sm == 5) base = (base & 0x1fU) | (unsigned(ext.reg4800) << 5);

        if (pm == 3U) {
            map_prg8(0x8000,base * 2U);
            map_prg8(0xa000,base * 2U+1U);
            map_prg8(0xc000,base * 2U);
            map_prg8(0xe000,base * 2U+1U);
        } else if (pm == 4U) {
            for (unsigned i=0;i<4;++i) map_prg8(0x8000+i*0x2000U, (base/2U)*4U+i);
        } else if (pm == 5U) {
            unsigned b=(base&~7U)|(ext.latch&7U);
            map_prg8(0x8000,b*2U);map_prg8(0xa000,b*2U+1U);
            b |= 7U;
            map_prg8(0xc000,b*2U);map_prg8(0xe000,b*2U+1U);
        } else {
            base <<= 1;
            const unsigned swap=(mode&0x40U)?0x4000U:0U;
            map_prg8(0x8000U^swap,(base&~mask)|(reg(6)&mask));
            map_prg8(0xa000U,(base&~mask)|(reg(7)&mask));
            map_prg8(0xc000U^swap,(base&~mask)|((extended()?reg(8):0xfeU)&mask));
            map_prg8(0xe000U,(base&~mask)|((extended()?reg(9):0xffU)&mask));
        }
    }
    virtual void update_chr_banks() {
        const unsigned sm=variant();
        unsigned mask=(ext.fk[0]&0x10U)?0x7fU:0xffU;
        unsigned base=unsigned(ext.fk[2])<<3;
        if (sm==3) base |= unsigned(ext.fk[6]) << 11;
        unsigned val[8];
        const bool whole=(ext.fk[0]&0x40U)!=0;
        if (whole) {
            const bool latch_on=((sm==1 || sm==5) && !(ext.fk[0]&0x20U));
            mask=latch_on ? ((ext.fk[0]&0x10U)?1U:3U) : 0U;
            // HST-162 ORs latch with outer CHR, unlike FK23C replacement.
            if (sm==5) base |= (unsigned(ext.latch)&mask)<<3;
            else base=(base&~(mask<<3))|((unsigned(ext.latch)&mask)<<3);
            for (unsigned i=0;i<8;++i) val[i]=base|i;
        } else if (extended()) {
            const unsigned idx[8]={0,10,1,11,2,3,4,5};
            for (unsigned i=0;i<8;++i) val[i]=(base&~mask)|(reg(idx[i])&mask);
        } else {
            val[0]=(base&~mask)|((reg(0)&0xfeU)&mask);
            val[1]=(base&~mask)|((reg(0)|1U)&mask);
            val[2]=(base&~mask)|((reg(1)&0xfeU)&mask);
            val[3]=(base&~mask)|((reg(1)|1U)&mask);
            for (unsigned i=4;i<8;++i)val[i]=(base&~mask)|(reg(i-2)&mask);
        }
        const unsigned swap=(mode&0x80U)?4U:0U;
        const bool mixed=(cart().chr_size()!=0);
        const bool outer_ram=(sm<=1 && (ext.fk[0]&0x20U));
        const bool fs_ram=(sm==2 && fs_extended_wram() && (ext.wramctl&0x04U));
        for (unsigned i=0;i<8;++i) {
            const unsigned a=(i^swap)*0x400U;
            if (mixed && (outer_ram || (fs_ram && val[i]<8U)))
                set_chr_ram_bank((nes_addr_t)a,bank_1k,(int)val[i]);
            else
                set_chr_bank((nes_addr_t)a,bank_1k,(int)val[i]);
        }
    }
    void apply_mirror() {
        if (cart().mirroring()&8) return;
        // FS005 one-screen mirroring requires A001.5 RAM-configuration mode.
        switch (ext.ext_mirror & (variant()==2 && fs_extended_wram() ? 3U : 1U)) {
            case 0:mirror_vert();break;
            case 1:mirror_horiz();break;
            case 2:mirror_single(0);break;
            default:mirror_single(1);break;
        }
    }
    unsigned sram_offset5000() const {
        return (((unsigned(ext.wramctl)+1U)&3U)*0x2000U)+0x1000U;
    }
    void sync_wram() {
        const bool enabled=(ext.wramctl&0x80U)!=0;
        enable_sram(enabled,(ext.wramctl&0x40U)!=0 && !fs_extended_wram());
        if (variant()==2) {
            set_sram_bank(fs_extended_wram()? (ext.wramctl&3U):0U);
            if (enabled && fs_extended_wram() && !outer_enabled())
                map_sram_mirror(0x5000,0x1000,sram_offset5000(),0x1000);
        }
    }
    void write_outer(nes_addr_t a, uint8_t v) {
        if (ext.first5 && a>0x5010U && a!=0x5ff3U) {
            ext.first5=0;
            ext.dip_auto=(a>=0x5020U && variant()!=2) ? 1 : 0;
        }
        if (!outer_enabled() || !(a&(0x10U<<ext.dip))) {
            if (variant()==2 && fs_extended_wram() && !outer_enabled() &&
                (ext.wramctl&0x80U)) {
                sram_data_ptr()[sram_offset5000()+(a&0xfffU)]=v;
            }
            return;
        }
        ext.fk[a&(variant()==3?7U:3U)]=v;
        update_prg_banks();update_chr_banks();
    }
public:
    AuroraVn216Mapper176() {memset(&ext,0,sizeof ext);}
    /* AURORA_M176_CHR256K_VN3: preserve NES2 CHR-RAM/NVRAM size hints. */
    long aurora_fs005_chr_ram_bytes() const {
        const long nes2 = cart().aurora_nes2_chr_ram_size();
        if (nes2 > 0) return nes2;
        /* NES2 without CHR-RAM and with CHR-ROM uses legacy 8 KiB.
           Legacy iNES FS005 and CHR-ROM-free NES2 FS005 default to 256 KiB. */
        if (cart().chr_size() && cart().nes2_header()) return 0x2000L;
        return 0x40000L;
    }
    virtual long chr_ram_size() const {
        return (variant()==2 && cart().chr_size()==0) ?
               aurora_fs005_chr_ram_bytes() : 0x2000L;
    }
    virtual long aux_chr_ram_size() const {
        return cart().chr_size() ?
               (variant()==2 ? aurora_fs005_chr_ram_bytes() : 0x2000L) : 0L;
    }
    virtual long aurora_extra_sram_save_size() const {
        return variant()==2 ? 0x8000L:0L;
    }
    virtual void reset_state() {
        const uint8_t old_dip=ext.dip,rotate=ext.dip_auto;
        Mapper004::reset_state();
        memset(&ext,0,sizeof ext);
        ext.dip=rotate?(uint8_t)((old_dip+1U)&7U):old_dip;
        ext.dip_auto=rotate;
        ext.first5=1;
        ext.extra[0]=0xfe;ext.extra[1]=0xff;
        ext.extra[2]=0xff;ext.extra[3]=0xff;
        ext.wramctl=variant()==2?0xc0:0x80;
        if (variant()==1)ext.fk[1]=0xff;
        mode=0; sram_mode=ext.wramctl;
    }
    virtual void apply_mapping() {
        // Do not invoke Mapper004::apply_mapping: it synthesizes writes to A000/A001.
        intercept_writes(0x5000,0x1000);
        if (variant()==2) intercept_reads(0x5000,0x1000);
        if (variant()==5) intercept_writes(0x4800,0x800);
        update_prg_banks();update_chr_banks();
        sync_wram();apply_mirror();start_frame();
    }
    virtual int read(nes_time_t, nes_addr_t a) {
        if (variant()==2 && a>=0x5000U && a<=0x5fffU &&
            fs_extended_wram() && !outer_enabled() && (ext.wramctl&0x80U))
            return sram_data_ptr()[sram_offset5000()+(a&0xfffU)];
        return -1;
    }
    virtual bool write_intercepted(nes_time_t,nes_addr_t a,int d) {
        const uint8_t v=(uint8_t)d;
        if (variant()==5 && a>=0x4800U && a<=0x4fffU) {
            ext.reg4800=v;update_prg_banks();return true;
        }
        if (a>=0x5000U && a<=0x5fffU) {
            write_outer(a,v);return true;
        }
        return false;
    }
    virtual void write(nes_time_t t,nes_addr_t a,int d) {
        const uint8_t v=(uint8_t)d;
        if (a<0x8000U) return;
        if (ext.latch!=v) {
            ext.latch=v;
            if (ext.fk[0]&0x40U) update_chr_banks();
            if (pmode()==5) update_prg_banks();
        }
        // The real 8025 PCB decodes E003, not ordinary MMC3 E001.
        if (a&2U) return;
        switch (a&0xf000U) {
        case 0x8000:case 0x9000:
            if (a&1U) {
                const unsigned idx=mode&(extended()?15U:7U);
                if (idx<8U) banks[idx]=v;
                else if (idx<12U) ext.extra[idx-8U]=v;
                if (idx>=6U && idx<=9U)update_prg_banks();
                else update_chr_banks();
            } else {
                const uint8_t old=mode;
                uint8_t next=v;
                if (variant()==2 && (v==0x46U || v==0x47U)) next^=1U;
                mode=next;
                if ((old^mode)&0x40U)update_prg_banks();
                if ((old^mode)&0x80U)update_chr_banks();
            }
            break;
        case 0xa000:case 0xb000:
            if (a&1U) {
                ext.wramctl=variant()==2 && (v&0x20U) ? v : (v&0xc0U);
                sram_mode=ext.wramctl;
                sync_wram();update_chr_banks();
            } else {
                ext.ext_mirror=v;apply_mirror();
            }
            break;
        default:
            // Preserve the existing QuickNES MMC3 scanline IRQ scheduler.
            Mapper004::write(t,a,d);
            break;
        }
    }
    virtual void save_state(mapper_state_t&out) {
        uint8_t raw[sizeof(mmc3_state_t)+sizeof(Ext)];
        memcpy(raw,static_cast<const mmc3_state_t*>(this),sizeof(mmc3_state_t));
        memcpy(raw+sizeof(mmc3_state_t),&ext,sizeof ext);
        out.write(raw,sizeof raw);
    }
    virtual void read_state(mapper_state_t const&in) {
        uint8_t raw[sizeof(mmc3_state_t)+sizeof(Ext)];
        memset(raw,0,sizeof raw);in.read(raw,sizeof raw);
        memcpy(static_cast<mmc3_state_t*>(this),raw,sizeof(mmc3_state_t));
        memcpy(&ext,raw+sizeof(mmc3_state_t),sizeof ext);
    }
};
