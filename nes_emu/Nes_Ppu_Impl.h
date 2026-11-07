
// NES PPU misc functions and setup

// Nes_Emu 0.7.0

/* AURORA_M163_VN2_CHR2007_A13A9_20261102: controle especifico do M163, fast path mantido. */
#ifndef NES_PPU_IMPL_H
#define NES_PPU_IMPL_H
/* AURORA_M79_MMC5_ACCURACY_VN207: mapper-specific BG/OBJ banking */

#include "nes_data.h"
class Nes_State_;
class Nes_Mapper;

class Nes_Ppu_Impl : public ppu_state_t {
	/* AURORA_VN215_1_MMC5_PRIVATE_ACCESS_FIX */
	friend class Nes_Ppu_Rendering;
public:
	Nes_Ppu_Impl();
	~Nes_Ppu_Impl();
	
	void reset( bool full_reset );
	
	// Setup
	const char * open_chr( const uint8_t*, long size );
	/* AURORA_FINAL10_SPECIAL_CHR_V1 */
	const char * configure_special_chr( const uint8_t*, long, long, long );
	void rebuild_chr( unsigned long begin, unsigned long end );
	void close_chr();
	void save_state( Nes_State_* out ) const;
	void load_state( Nes_State_ const& );
	
	enum { image_width = 256 };
	enum { image_height = 240 };
	enum { image_left = 8 };
	enum { buffer_width = image_width + 16 };
	enum { buffer_height = image_height };
	
	int write_2007( int );
	
	// Host palette
	enum { palette_increment = 64 };
	short* host_palette;
	int palette_begin;
	int max_palette_size;
	int palette_size; // set after frame is rendered
	
	// Mapping
	enum { vaddr_clock_mask = 0x1000 };
	void set_nt_banks( int bank0, int bank1, int bank2, int bank3 );
	/* vN174 MMC5: explicit 1 KiB nametable source; other mappers untouched. */
	void set_nt_bank_external( int page, uint8_t* bytes, bool writable );
	void set_chr_bank( int addr, int size, long data );
	void set_chr_bank_ex( int addr, int size, long data );
	// vN204: independent background CHR banking for MMC5 8x16 sprites.
	// Sprite fetches retain chr_pages; BG fetches use mmc5_bg_pages when active.
	void set_mmc5_bg_enabled( bool on ) { mmc5_bg_enabled = on; }
	void set_mmc5_split(bool on,bool right,unsigned width,unsigned scroll,
	                        unsigned bank,const uint8_t* nt) {
		mmc5_split_on=on;mmc5_split_right=right;
		mmc5_split_width=width;mmc5_split_scroll=scroll;
		mmc5_split_bank=bank;mmc5_split_nt=nt;
	}
	bool mmc5_split_tile(int tile_x) const {
		if (!mmc5_split_on || !(w2001&0x08) || tile_x<0 || tile_x>=32) return false;
		return mmc5_split_right ? tile_x>=int(mmc5_split_width) : tile_x<int(mmc5_split_width);
	}
	int mmc5_split_y(int y) const {
		int v=(y+int(mmc5_split_scroll))%240;return v<0?v+240:v;
	}
	void set_mmc5_bg_chr_bank( int addr, int size, long bank )
	{
		if ( chr_size <= 0 ) return;
		for ( int off=0; off<size; off+=0x400 )
		{
			const unsigned page = (unsigned)(addr + off) >> 10;
			if ( page >= 8 ) continue;
			long offset = (bank * (long)size + off) % chr_size;
			if ( offset < 0 ) offset += chr_size;
			mmc5_bg_pages[page] = offset - (long)page * 0x400L;
		}
	}

	void set_chr_ram_bank( int addr, int size, int bank );
	void set_chr_read_or( int mask );
	void set_nt_bank_chr( int page, long chr_1k_bank );
	void set_vram_address_hook( Nes_Mapper* m ) { vram_address_hook = m; }
    /* vN2 M163: inativo para qualquer outro mapper. */
    void set_mapper163_chr_mode(bool present, bool auto_on) {
        mapper163_chr_present = present;
        mapper163_chr_auto_active = auto_on;
    }
	void notify_vram_address( int addr );
	void notify_vram_data_write( int addr );
	/* AURORA_QN_PEC586_1BPP_PPU_V7_20260917 */
	void set_pec586_1bpp_mode( bool enabled ) { pec586_1bpp_mode = enabled; }

	/* AURORA_V3_QN_MMC_ACCURACY_KRAZY_CLEANUP_20260831: removed unused Krazy mirroring diagnostic helper. */
	
	// Enable/disable MMC5 extended-attribute (ExGrafix) background rendering.
	// exram is the 1 KiB ExRAM buffer (null disables); chr_high supplies the
	// $5130 upper CHR address bits. Only the MMC5 mapper calls this.
	void set_exgrafix( uint8_t const* exram, int chr_high )
	{
		exgrafix_exram = exram;
		exgrafix_chr_base = (long) chr_high << 18;
		exgrafix_chr_mask = chr_size ? chr_size - 1 : 0;
	}
	
	// Nametable and CHR RAM
	enum { nt_ram_size = 0x1000 };
	enum { chr_addr_size = 0x2000 };
	enum { bytes_per_tile = 16 };
	enum { chr_tile_count = chr_addr_size / bytes_per_tile };
	enum { mini_offscreen_height = 16 }; // double-height sprite
	struct impl_t
	{
		uint8_t nt_ram [nt_ram_size];
		uint8_t chr_ram [chr_addr_size];
		union {
			uint32_t clip_buf [256 * 2];
			uint8_t mini_offscreen [buffer_width * mini_offscreen_height];
		};
	};
	impl_t* impl;
	enum { scanline_len = 341 };
	
protected:
	uint8_t spr_ram [0x100];
	void begin_frame();
	void run_hblank( int );
	int sprite_height() const { return (w2000 >> 2 & 8) + 8; }

	// MMC5 extended-attribute mode (ExGrafix). When exgrafix_exram is non-null,
	// the background renderer selects each tile's 4 KiB CHR bank and palette
	// from the per-tile ExRAM byte instead of the normal CHR mapping. Null for
	// every other game and mode, so their rendering is completely unaffected.
	uint8_t const* exgrafix_exram; // 1 KiB ExRAM, indexed by nametable offset
	long exgrafix_chr_base;        // $5130 upper CHR bits, pre-shifted to bytes
	long exgrafix_chr_mask;        // (chr_size - 1), for wrapping the bank

	// Byte offset into the tile cache for an ExGrafix background tile: the
	// ExRAM byte's low 6 bits pick a 4 KiB CHR bank, the nametable value picks
	// the tile within it. Mirrors the reference (FCEUmm) fetch.
	long exgrafix_tile_offset( int exram_byte, int tile ) const
	{
		long bank = ((long) (exram_byte & 0x3f) << 12) + exgrafix_chr_base;
		return (bank + tile * bytes_per_tile) & exgrafix_chr_mask;
	}
	
protected: //friend class Nes_Ppu; private:
	
	int addr_inc; // pre-calculated $2007 increment (based on w2001 & 0x04)
	int read_2007( int addr );
	
	enum { last_sprite_max_scanline = 240 };
	long recalc_sprite_max( int scanline );
	int first_opaque_sprite_line();
	
protected: //friend class Nes_Ppu_Rendering; private:

	unsigned long palette_offset;
	int palette_changed;
	void capture_palette();
	
	bool any_tiles_modified;
	bool chr_is_writable;
	void update_tiles( int first_tile );
	
	typedef uint32_t cache_t;
	typedef cache_t cached_tile_t [4];
	cached_tile_t const& get_bg_tile( int index );
	cached_tile_t const& get_bg_tile_pec586( int tile, int nt_addr );
	cached_tile_t const& get_bg_tile_ex( int exram_byte, int tile );
	cached_tile_t const& get_bg_tile_split( int tile ) const;
	bool pec586_1bpp_enabled() const { return pec586_1bpp_mode; }
	cached_tile_t const& get_sprite_tile( uint8_t const* sprite );
	uint8_t* get_nametable( int addr ) { return nt_banks [addr >> 10 & 3]; };
	
private:
	
	static int map_palette( int addr );
	int sprite_tile_index( uint8_t const* sprite ) const;
	
	// Mapping
	enum { chr_page_size = 0x400 };
	long chr_pages [chr_addr_size / chr_page_size];
	/* vN204 MMC5: only enabled on mapper 5; no extra path for other carts. */
	bool mmc5_bg_enabled;
	bool mmc5_split_on,mmc5_split_right;
	unsigned mmc5_split_width,mmc5_split_scroll,mmc5_split_bank;
	const uint8_t* mmc5_split_nt;
	long mmc5_bg_pages [chr_addr_size / chr_page_size];
	long chr_pages_ex [chr_addr_size / chr_page_size];
	long map_chr_addr( unsigned a ) /*const*/
	{
		if (!mmc24_enabled)
			return chr_pages [a / chr_page_size] + a;

		int page = a >> 12 & 1;
		int newval0 = (a & 0xff0) != 0xfd0;
		int newval1 = (a & 0xff0) == 0xfe0;

		long ret;
		if (mmc24_latched[page])
			ret = chr_pages_ex [a / chr_page_size] + a;
		else
			ret = chr_pages [a / chr_page_size] + a;

		mmc24_latched[page] &= newval0;
		mmc24_latched[page] |= newval1;

		return ret;
	}
	uint8_t* nt_banks [4];
	bool nt_writable [4];
	bool nt_extra_ram_used;
	bool special_nt_mode;
	Nes_Mapper* vram_address_hook;
    bool mapper163_chr_present;
    bool mapper163_chr_auto_active;

	bool pec586_1bpp_mode;
	cached_tile_t pec586_tile_scratch;

	bool mmc24_enabled;
	uint8_t mmc24_latched [2];
	
	// CHR data
	uint8_t const* chr_data; // points to chr ram when there is no read-only data
	uint8_t* chr_ram; // always points to impl->chr_ram; makes write_2007() faster
	long chr_size;
	uint8_t* special_chr_data;
	long special_chr_rom_size;
	long special_chr_ram_offset;
	long special_chr_ram_size;
	bool special_chr_mode;
	bool chr_page_writable [chr_addr_size / chr_page_size];
	uint8_t chr_read_or_mask;
	uint8_t const* map_chr( int addr ) { return &chr_data [map_chr_addr( addr )]; }
	
	// CHR cache
	cached_tile_t* tile_cache;
	cached_tile_t* flipped_tiles;
	uint8_t* tile_cache_mem;
	union {
		uint8_t modified_tiles [chr_tile_count / 8];
		uint32_t align_;
	};
	void all_tiles_modified();
	void update_tile( int index );
};

inline void Nes_Ppu_Impl::set_nt_banks( int bank0, int bank1, int bank2, int bank3 )
{
	/* AURORA_FINAL10_INCREMENTAL_V3
	 * Original QuickNES pointer mapping is kept exactly; metadata only
	 * protects mapper-specific CHR-backed nametables. */
	uint8_t* nt_ram = impl->nt_ram;
	nt_banks [0] = &nt_ram [bank0 * 0x400];
	nt_banks [1] = &nt_ram [bank1 * 0x400];
	nt_banks [2] = &nt_ram [bank2 * 0x400];
	nt_banks [3] = &nt_ram [bank3 * 0x400];
	nt_writable [0] = true;
	nt_writable [1] = true;
	nt_writable [2] = true;
	nt_writable [3] = true;
	special_nt_mode = false;
	nt_extra_ram_used = ((bank0 | bank1 | bank2 | bank3) & 2) != 0;
}

inline void Nes_Ppu_Impl::set_nt_bank_external(int page,uint8_t* bytes,bool writable)
{
	if ((unsigned)page >= 4 || !bytes) return;
	nt_banks[page] = bytes;
	nt_writable[page] = writable;
	special_nt_mode = true;
}

inline int Nes_Ppu_Impl::map_palette( int addr )
{
	if ( (addr & 3) == 0 )
		addr &= 0x0f; // 0x10, 0x14, 0x18, 0x1c map to 0x00, 0x04, 0x08, 0x0c
	return addr & 0x1f;
}

inline int Nes_Ppu_Impl::sprite_tile_index( uint8_t const* sprite ) const
{
	int tile = sprite [1] + (w2000 << 5 & 0x100);
	if ( w2000 & 0x20 )
		tile = (tile & 1) * 0x100 + (tile & 0xfe);
	return tile;
}

inline int Nes_Ppu_Impl::write_2007( int data )
{
	/* AURORA_FINAL10_INCREMENTAL_V3
	 * Special path only. If neither flag is active, execution falls into
	 * the exact write_2007 body captured from the pre-patch tree. */
	if ( special_chr_mode || special_nt_mode )
	{
		int raw_addr = vram_addr;
		int changed = raw_addr + addr_inc;
		vram_addr = changed;
		changed ^= raw_addr;
		int addr = raw_addr & 0x3fff;
		notify_vram_address( addr );
		if ( vram_address_hook && (unsigned)addr < 0x2000U )
			notify_vram_data_write( addr );

		if ( (unsigned) addr < 0x2000 )
		{
			if ( special_chr_mode )
			{
				int page = addr / chr_page_size;
				if ( chr_page_writable [page] )
				{
					long physical = chr_pages [page] + addr;
					if ( (unsigned long) physical < (unsigned long) chr_size )
					{
						special_chr_data [physical] = (uint8_t) data;
						update_tile( (int) physical / bytes_per_tile );
					}
				}
			}
			else
			{
				/* Mapper 68: keep the legacy CHR-ROM shadow-write behavior. */
				unsigned const divisor = bytes_per_tile * 8;
				int mod_index = (unsigned) addr / divisor % (0x4000 / divisor);
				if ( (unsigned) mod_index < 0x2000 / divisor )
				{
					int mod = modified_tiles [mod_index];
					chr_ram [addr] = data;
					any_tiles_modified = true;
					modified_tiles [mod_index] = mod | (1 << ((unsigned) addr / bytes_per_tile % 8));
				}
			}
		}
		else if ( addr < 0x3f00 )
		{
			int page = (addr >> 10) & 3;
			if ( nt_writable [page] )
				get_nametable( addr ) [addr & 0x3ff] = data;
		}
		else
		{
			data &= 0x3f;
			uint8_t& entry = palette [map_palette( addr )];
			int palette_diff = entry ^ data;
			entry = data;
			if ( palette_diff ) palette_changed = 0x18;
		}
		return changed;
	}

	int addr = vram_addr;
	uint8_t * chr_ram = this->chr_ram; // pre-read
	int changed = addr + addr_inc;
	unsigned const divisor = bytes_per_tile * 8;
	int mod_index = (unsigned) addr / divisor % (0x4000 / divisor);
	vram_addr = changed;
	changed ^= addr;
	addr &= 0x3fff;
	
	/* AURORA M163 vN2: a CPU escreve pela porta $2007, mas a CHR-RAM
	 * fisica pode estar na outra metade de 4 KiB. O antigo caminho
	 * rapida escrevia em chr_ram[addr] ignorando chr_pages[...].
	 * Aplicar SOMENTE quando o mapper 163 habilitou CHR auto.
	 * Em $2000-$3FFF, notificar A13/A9 e seguir caminho NT/paleta usual. */
	/* O latch A9/A13 continua ativo mesmo com o modo automático desligado. */
	if (mapper163_chr_present)
		notify_vram_address(addr);
	if (mapper163_chr_auto_active)
	{
		if ((unsigned)addr < 0x2000U)
		{
			const long physical = map_chr_addr((unsigned)addr);
			if ((unsigned long)physical < (unsigned long)chr_size)
			{
				chr_ram[physical] = (uint8_t)data;
				const unsigned tile = (unsigned)physical / bytes_per_tile;
				modified_tiles[tile >> 3] |= (uint8_t)(1U << (tile & 7U));
				any_tiles_modified = true;
			}
			return changed;
		}
	}
	// use index into modified_tiles [] since it's calculated sooner than addr is masked
	if ( (unsigned) mod_index < 0x2000 / divisor )
	{
		// Avoid overhead of checking for read-only CHR; if that is the case,
		// this modification will be ignored.
		int mod = modified_tiles [mod_index];
		chr_ram [addr] = data;
		any_tiles_modified = true;
		modified_tiles [mod_index] = mod | (1 << ((unsigned) addr / bytes_per_tile % 8));
	}
	else if ( addr < 0x3f00 )
	{
		get_nametable( addr ) [addr & 0x3ff] = data;
	}
	else
	{
		data &= 0x3f;
		uint8_t& entry = palette [map_palette( addr )];
		int changed = entry ^ data;
		entry = data;
		if ( changed )
			palette_changed = 0x18;
	}
	
	return changed;

}
inline void Nes_Ppu_Impl::begin_frame()
{
	palette_changed = 0x18;
	palette_size = 0;
	palette_offset = palette_begin * 0x01010101;
	addr_inc = w2000 & 4 ? 32 : 1;
}

#endif
