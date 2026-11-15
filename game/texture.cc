#include "texture.hh"

#include "configuration.hh"
#include "game.hh"
#include "graphic/video_driver.hh"
#include "log.hh"
#include "screen.hh"
#include "svg.hh"
#include "util.hh"

#include <atomic>
#include <cmath>
#include <cctype>
#include <condition_variable>
#include <stdexcept>
#include <sstream>
#include <thread>
#include <vector>

Shader& getShader(Window& window, std::string const& name) {
	return window.shader(name);  // FIXME
}

XScreenPos Dimensions::screenX() const {
	switch (m_screenXAnchor) {
	  case XAnchor::MIDDLE: return XScreenPos(0.0f);
	  case XAnchor::LEFT: return XScreenPos(-0.5f);
	  case XAnchor::RIGHT: return XScreenPos(0.5f);
	}
	throw std::logic_error("Dimensions::screenX(): unknown m_screenXAnchor value");
}

YScreenPos Dimensions::screenY() const {
	switch (m_screenYAnchor) {
	  case YAnchor::CENTER: return YScreenPos(0.0f);
	  case YAnchor::TOP: return YScreenPos(-0.5f);
	  case YAnchor::BOTTOM: return YScreenPos(0.5f);
	}
	throw std::logic_error("Dimensions::screenY(): unknown m_screenYAnchor value");
}

Dimensions::InitStates Dimensions::initialized() const {
	bool _ar = !almostEqual(m_ar, 0.0f) && !std::isnan(m_ar);
	bool _w = !almostEqual(m_w.rawValue(), 0.0f) && !std::isnan(m_w);
	bool _h = !almostEqual(m_h.rawValue(), 0.0f) && !std::isnan(m_h);

	if (_ar && _w && _h) return InitStates::ALL;
	if (_w && _h) return InitStates::HEIGHTWIDTH;
	if (_ar) return InitStates::AR;
	return InitStates::NONE;
}

Dimensions& Dimensions::middle(XScreenPos x, bool keepAnchor) {
	m_x = x;
	if (!keepAnchor) m_screenXAnchor = XAnchor::MIDDLE;
	m_xAnchor = XAnchor::MIDDLE;
	return *this;
}
Dimensions& Dimensions::left(XScreenPos x, bool keepAnchor) {
	m_x = x;
	if (!keepAnchor) m_screenXAnchor = XAnchor::MIDDLE;
	m_xAnchor = XAnchor::LEFT;
	return *this;
}
Dimensions& Dimensions::right(XScreenPos x, bool keepAnchor) {
	m_x = x;
	if (!keepAnchor) m_screenXAnchor = XAnchor::MIDDLE;
	m_xAnchor = XAnchor::RIGHT;
	return *this;
}
Dimensions& Dimensions::screenMiddle(XScreenPos x) {
	m_screenXAnchor = XAnchor::MIDDLE;
	middle(x, true);
	return *this;
}
Dimensions& Dimensions::screenLeft(XScreenPos x) {
	m_screenXAnchor = XAnchor::LEFT;
	left(x, true);
	return *this;
}
Dimensions& Dimensions::screenRight(XScreenPos x) {
	m_screenXAnchor = XAnchor::RIGHT;
	right(x, true);
	return *this;
}
Dimensions& Dimensions::center(YScreenPos y, bool keepAnchor) {
	m_y = y;
	if (!keepAnchor) m_screenYAnchor = YAnchor::CENTER;
	m_yAnchor = YAnchor::CENTER;
	return *this;
}
Dimensions& Dimensions::top(YScreenPos y, bool keepAnchor) {
	m_y = y;
	if (!keepAnchor) m_screenYAnchor = YAnchor::CENTER;
	m_yAnchor = YAnchor::TOP;
	return *this;
}
Dimensions& Dimensions::bottom(YScreenPos y, bool keepAnchor) {
	m_y = y;
	if (!keepAnchor) m_screenYAnchor = YAnchor::CENTER;	
	m_yAnchor = YAnchor::BOTTOM;
	return *this;
}
Dimensions& Dimensions::screenCenter(YScreenPos y) {
	m_screenYAnchor = YAnchor::CENTER;
	center(y, true);
	return *this;
}
Dimensions& Dimensions::screenTop(YScreenPos y) {
	m_screenYAnchor = YAnchor::TOP;
	top(y, true);
	return *this;
}
Dimensions& Dimensions::screenBottom(YScreenPos y) {
	m_screenYAnchor = YAnchor::BOTTOM;
	bottom(y, true);
	return *this;
}
Dimensions& Dimensions::ar(float ar) {
	m_ar = ar;
	return fixedWidth(m_w);
}

Dimensions& Dimensions::fixedWidth(XScreenPos w) {
		if (almostEqual(m_ar, 0.0f)) return *this; // no-op if Dimensions not actually initialized.
// 		SpdLogger::notice(LogSystem::IMAGE, "fixedWidth() before, w={}, Dimensions={}", w, *this);
		m_w = w;
		m_h = (w / m_ar).rawValue();
// 		SpdLogger::notice(LogSystem::IMAGE, "fixedWidth() after, w={}, Dimensions={}", w, *this);
		return *this;
	}

Dimensions& Dimensions::fitInside(XScreenPos w, YScreenPos h) {
	return fitInternal(w, h, false);
}
/// fits outside
Dimensions& Dimensions::fitOutside(XScreenPos w, YScreenPos h) {
	return fitInternal(w, h, true);
}

Dimensions& Dimensions::fixedHeight(YScreenPos h) {
		if (almostEqual(m_ar, 0.0f)) return *this; // no-op if Dimensions not actually initialized.
// 		SpdLogger::notice(LogSystem::IMAGE, "fixedHeight() before, h={}, Dimensions={}", h, *this);
		m_w = h.adjustedValue() * m_ar;
		m_h = h;
// 		SpdLogger::notice(LogSystem::IMAGE, "fixedHeight() after, h={}, Dimensions={}", h, *this);
		return *this;
	}
	
Dimensions& Dimensions::move(XScreenPos x, YScreenPos y) {
	m_x += x;
	m_y += y;
	return *this;
}
	float Dimensions::ar() const {
	return m_ar;
}
XScreenPos Dimensions::x1() const {
	switch (m_xAnchor) {
	  case XAnchor::LEFT: return screenX() + m_x;
	  case XAnchor::MIDDLE: return screenX() + m_x - 0.5f * m_w;
	  case XAnchor::RIGHT: return screenX() + m_x - m_w;
	}
	throw std::logic_error("Unknown value in Dimensions::m_xAnchor");
	}
YScreenPos Dimensions::y1() const {
	switch (m_yAnchor) {
	  case YAnchor::TOP: return screenY() + m_y;
	  case YAnchor::CENTER: return screenY() + m_y - 0.5f * m_h;
	  case YAnchor::BOTTOM: return screenY() + m_y - m_h;
	}
	throw std::logic_error("Unknown value in Dimensions::m_yAnchor");
	}
XScreenPos Dimensions::x2() const {
	return x1() + w();
}
YScreenPos Dimensions::y2() const {
	return y1() + h();
}
XScreenPos Dimensions::xc() const {
	return x1() + 0.5f * w();
}
YScreenPos Dimensions::yc() const {
	return y1() + 0.5f * h();
}
XScreenPos Dimensions::w() const {
	return m_w;
}
YScreenPos Dimensions::h() const {
	return m_h;
}

Dimensions& Dimensions::stretch(XScreenPos w, YScreenPos h) {
	std::string logMsg{"Dimensions::stretch(XScreenPos, YScreenPos)..."};
	fmt::format_to(std::back_inserter(logMsg), " w: {}, h: {}, ar: {}", m_w, m_h, ar());
	m_w = w;
	m_h = h;
	if (!almostEqual(h.rawValue(), 0.0f)) {
		m_ar = w / h.rawValue();
	}
	fmt::format_to(std::back_inserter(logMsg), ", new w: {}, new h: {}, new ar: {}", m_w, m_h, ar());
	SpdLogger::notice(LogSystem::IMAGE, "{}", logMsg);
	return *this;
}

Dimensions& Dimensions::fitInternal(XScreenPos w, YScreenPos h, bool outside) {
	float xRatio, yRatio, factor;
	float containerWidth = w;
	float containerHeight = h.rawValue();
	std::string logMsg{"fitInternal() "};
	switch (initialized()) {
		case InitStates::NONE: return *this; // No-op if uninitialized.
		case InitStates::ALL: [[fallthrough]];
		case InitStates::HEIGHTWIDTH:
			logMsg += ", initialized state: HEIGHTWIDTH";
			xRatio = containerWidth / m_w;
			yRatio = containerHeight / m_h.rawValue();
			break;
		case InitStates::AR: // Use dummy height and width, we only care about AR.
			logMsg += ", initialized state: AR";
			m_h = h;
			yRatio = 1.0f;
			xRatio = yRatio * m_ar;
			m_w = h * m_ar;
			break;
	}
	if (outside) {
		factor = std::fmax(xRatio, yRatio);
	}
	else {
		factor = std::fmin(xRatio, yRatio);
	}
	m_w *= factor;
	m_h *= factor;
	fmt::format_to(std::back_inserter(logMsg), ", w={}, h={}, xRatio={:.4f}, yRatio={:.4f}, factor={:.4f}, containerWidth={:.4f}, containerHeight={:.4f}, *this={}", w, h, xRatio, yRatio, factor, containerWidth, containerHeight, *this);
	SpdLogger::notice(LogSystem::IMAGE, "{}", logMsg);
	return *this;
}

struct Job {
	fs::path name;
	typedef std::function<void (Bitmap& bitmap)> ApplyFunc;
	ApplyFunc apply;
	Bitmap bitmap;
	Job() {}
	Job(fs::path const& n, ApplyFunc const& a): name(n), apply(a) {}
};

class TextureLoader::Impl {
	/// Load a file from disk into a buffer
	static void load(Bitmap& bitmap, fs::path const& name) {
		try {
			auto const ext = toLower(name.extension().string());
			if (!fs::is_regular_file(name))
			{
				throw std::runtime_error("File not found: " + name.string());
			}
			else
			{
				const ImageType image_type{getImageType(name.string())};
				if (image_type == ImageType::SVG)
					loadSVG(bitmap, name);
				else if (image_type == ImageType::JPEG)
					loadJPEG(bitmap, name);
				else if (image_type == ImageType::PNG)
					loadPNG(bitmap, name);
				else if (image_type == ImageType::WEBP)
					loadWEBP(bitmap, name);
				else
					throw std::runtime_error("Unknown image file format: " + name.string());
			}
		}
		catch (std::exception& e) {
			SpdLogger::error(LogSystem::IMAGE, "Error loading texture, exception={}", e.what());
		}
	}
	std::atomic<bool> m_quit{false};
	std::mutex m_mutex;
	std::condition_variable m_condition;
	typedef std::map<void const*, Job> Jobs;
	Jobs m_jobs;
	std::thread m_thread;
public:
	Impl(): m_quit(), m_thread(&Impl::run, this) {}
	~Impl() {
		m_quit = true;
		m_condition.notify_one();
		m_thread.join();
	}
	/// The loader main loop: poll for image load jobs and load into RAM
	void run() {
		while (!m_quit) {
			void const* target = nullptr;
			fs::path name;
			{
				// Poll for jobs to be done
				std::unique_lock<std::mutex> l(m_mutex);
				for (auto& job: m_jobs) {
					if (job.second.name.empty()) continue;  // Job already done
					name = job.second.name;
					target = job.first;
					break;
				}
				// If not found, wait for one
				if (!target) {
					m_condition.wait(l);
					continue;
				}
			}
			// Load image file into buffer
			Bitmap bitmap;
			load(bitmap, name);
			// Store the result
			std::lock_guard<std::mutex> l(m_mutex);
			auto it = m_jobs.find(target);
			if (it == m_jobs.end()) continue;  // The job has been removed already
			it->second.name.clear();  // Mark the job completed
			it->second.bitmap.swap(bitmap);  // Store the bitmap (if we got any)
		}
	}
	/// Add a new job, using calling Texture's address as unique ID.
	void push(void const* t, Job const& job) {
		std::lock_guard<std::mutex> l(m_mutex);
		m_jobs[t] = job;
		m_condition.notify_one();
	}
	/// Cancel a job in progress (no effect if the job has already completed)
	void remove(void const* t) {
		std::lock_guard<std::mutex> l(m_mutex);
		m_jobs.erase(t);
	}
	/// Upload all completed jobs to OpenGL (must be called from a valid OpenGL context)
	void apply() {
		std::lock_guard<std::mutex> l(m_mutex);
		for (auto it = m_jobs.begin(); it != m_jobs.end();) {
			{
				Job& j = it->second;
				if (!j.name.empty()) { ++it; continue;
}  // Job incomplete, skip it
				j.apply(j.bitmap);  // Upload to OpenGL
			}
			m_jobs.erase(it++);
		}
	}
};

std::unique_ptr<TextureLoader::Impl> ldr = nullptr;

TextureLoader::TextureLoader() {
	if (ldr) throw std::logic_error("Texture Loader initialized twice. There can be only one.");
	ldr = std::make_unique<Impl>();
}

TextureLoader::~TextureLoader() {
	ldr.reset();
}

void updateTextures() {
	ldr->apply();
}

template <typename T> void loader(T* target, fs::path const& name) {
	// Temporarily add 1x1 pixel black texture
	Bitmap bitmap;
	bitmap.fmt = pix::Format::RGB;
	target->load(bitmap);
	// Ask the loader to retrieve the image
	ldr->push(target, Job(name, [target](Bitmap& bitmap){
		target->load(bitmap);
	}));
}

Texture::Texture(fs::path const& filename) : _file(filename) {
	loader(this, filename);
}

Texture::~Texture() { ldr->remove(this);
}

// Stuff for converting pix::Format into OpenGL enum values & other flags
namespace {
	struct PixFmt {
		PixFmt() = default;
		PixFmt(GLenum f, GLenum t, bool s): format(f), type(t), swap(s) {}
		GLenum format = GL_RGB;
		GLenum type = GL_UNSIGNED_BYTE;
		bool swap = false;  // Reverse byte order
	};
	struct PixFormats {
		typedef std::map<pix::Format, PixFmt> Map;
		Map m;
		PixFormats() {
			using namespace pix;
			m[Format::RGB] = PixFmt(GL_RGB, GL_UNSIGNED_BYTE, false);
			m[Format::BGR] = PixFmt(GL_BGR, GL_UNSIGNED_BYTE, true);
			m[Format::CHAR_RGBA] = PixFmt(GL_RGBA, GL_UNSIGNED_BYTE, false);
			m[Format::INT_ARGB] = PixFmt(GL_BGRA, GL_UNSIGNED_INT_8_8_8_8, true);
		}
	} pixFormats;
	PixFmt const& getPixFmt(pix::Format format) {
		PixFormats::Map::const_iterator it = pixFormats.m.find(format);
		if (it != pixFormats.m.end()) return it->second;
		throw std::logic_error("Unknown pixel format");
	}
	GLint internalFormat(bool linear) {
		return (!linear && GL_EXT_framebuffer_sRGB ? GL_SRGB_ALPHA : GL_RGBA);
	}
}

void Texture::load(Bitmap const& bitmap, bool isText) {
	glutil::GLErrorChecker glerror("Texture::load");
	// Initialize dimensions
	m_width = static_cast<float>(bitmap.width);
	m_height = static_cast<float>(bitmap.height);
	SpdLogger::notice(LogSystem::OPENGL, "Texture::load, name={}, dimensions={}, bitmap.width={}, bitmap.height={}, bitmap.ar={:.5f}", _file, dimensions, bitmap.width, bitmap.height, bitmap.ar);
	if (!almostEqual(bitmap.ar, 0.0f) || (!almostEqual(m_width, 0.0f) && !almostEqual(m_height, 0.0f))) {
		XScreenPos textureWidth = bitmap.width / (Window::isHiDPI() ? Window::screenW() / 2.0f : Window::screenW() / 1.0f);
		YScreenPos textureHeight = textureWidth.rawValue() / bitmap.ar;
		dimensions = Dimensions(bitmap.ar).middle().center().fitInside(textureWidth, textureHeight);
	}
	m_premultiplied = bitmap.linearPremul;

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(type(), id());

	// When texture area is small, bilinear filter the closest mipmap
	glTexParameterf(type(), GL_TEXTURE_MIN_FILTER, isText ? GL_LINEAR : GL_LINEAR_MIPMAP_NEAREST);
	// When texture area is large, bilinear filter the original
	glTexParameterf(type(), GL_TEXTURE_MAG_FILTER, isText ? GL_NEAREST : GL_LINEAR);
	if (!isText) glTexParameterf(type(), GL_TEXTURE_MAX_LEVEL, 4);
	glerror.check("glTexParameterf");

	// Anisotropy is potential trouble maker
	if (epoxy_has_gl_extension("GL_EXT_texture_filter_anisotropic")) {
		glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, 16.0f);
		glerror.check("MAX_ANISOTROPY_EXT");
	}

	// Load the data into texture
	PixFmt const& f = getPixFmt(bitmap.fmt);
	glPixelStorei(GL_UNPACK_SWAP_BYTES, f.swap);
	glTexImage2D(type(), 0, internalFormat(bitmap.linearPremul), bitmap.width, bitmap.height, 0, f.format, f.type, bitmap.data());
	if (!isText) glGenerateMipmap(type());
}

void Texture::draw(Window& window) const {
	if (empty()) return;
	// FIXME: This gets image alpha handling right but our ColorMatrix system always assumes premultiplied alpha
	// (will produce incorrect results for fade effects)
	glBlendFunc(m_premultiplied ? GL_ONE : GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	draw(window, dimensions, TexCoords(tex.x1.rawValue(), tex.y1.rawValue(), tex.x2.rawValue(), tex.y2.rawValue()));
}

void Texture::draw(Window& window, glmath::mat3 const& matrix) const {
	if (empty()) return;
	// FIXME: This gets image alpha handling right but our ColorMatrix system always assumes premultiplied alpha
	// (will produce incorrect results for fade effects)
	glBlendFunc(m_premultiplied ? GL_ONE : GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	draw(window, dimensions, TexCoords(tex.x1.rawValue(), tex.y1.rawValue(), tex.x2.rawValue(), tex.y2.rawValue()), matrix);
}
