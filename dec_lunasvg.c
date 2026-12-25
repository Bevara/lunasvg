/*
 *			GPAC - Multimedia Framework C SDK
 *
 *  This file is part of GPAC / SVG decoder filter, based on lunasvg
 *  (https://github.com/sammycage/lunasvg).
 *
 *  Takes a whole drawing and outputs one raw RGB frame, on white, at the size
 *  it asks for or, when that is less, 1024 pixels on its longer side. See
 *  svg_render.cpp.
 */

#include <gpac/filters.h>
#include <gpac/constants.h>
#include <string.h>
#include <stdlib.h>

#include "svg_render.h"

typedef struct
{
	GF_FilterPid *ipid, *opid;
} GF_LunaSVGCtx;

static GF_Err lunasvgdec_configure_pid(GF_Filter *filter, GF_FilterPid *pid, Bool is_remove)
{
	GF_LunaSVGCtx *ctx = (GF_LunaSVGCtx *)gf_filter_get_udta(filter);

	if (is_remove)
	{
		if (ctx->opid)
		{
			gf_filter_pid_remove(ctx->opid);
			ctx->opid = NULL;
		}
		ctx->ipid = NULL;
		return GF_OK;
	}
	if (!gf_filter_pid_check_caps(pid))
		return GF_NOT_SUPPORTED;

	ctx->ipid = pid;
	gf_filter_pid_set_framing_mode(pid, GF_TRUE);

	if (!ctx->opid)
		ctx->opid = gf_filter_pid_new(filter);

	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_STREAM_TYPE, &PROP_UINT(GF_STREAM_VISUAL));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_CODECID, &PROP_UINT(GF_CODECID_RAW));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_PIXFMT, &PROP_UINT(GF_PIXEL_RGB));

	return GF_OK;
}

static GF_Err lunasvgdec_process(GF_Filter *filter)
{
	GF_FilterPacket *pck, *dst_pck;
	u8 *data, *output;
	u32 size, width, height;
	SVGPicture pic;
	SVGStatus status;
	GF_LunaSVGCtx *ctx = (GF_LunaSVGCtx *)gf_filter_get_udta(filter);

	pck = gf_filter_pid_get_packet(ctx->ipid);
	if (!pck)
	{
		if (gf_filter_pid_is_eos(ctx->ipid))
		{
			gf_filter_pid_set_eos(ctx->opid);
			return GF_EOS;
		}
		return GF_OK;
	}
	data = (u8 *)gf_filter_pck_get_data(pck, &size);
	if (!data)
	{
		gf_filter_pid_drop_packet(ctx->ipid);
		return GF_IO_ERR;
	}

	/* (a file is one picture) */
	status = svg_render(data, size, &pic);
	gf_filter_pid_drop_packet(ctx->ipid);

	switch (status)
	{
	case SVG_OK:
		break;
	case SVG_NO_MEMORY:
		return GF_OUT_OF_MEM;
	default:
		GF_LOG(GF_LOG_ERROR, GF_LOG_CODEC, ("[SVGDec] not an SVG drawing, or a damaged one\n"));
		return GF_NON_COMPLIANT_BITSTREAM;
	}

	width = (u32)pic.width;
	height = (u32)pic.height;
	GF_LOG(GF_LOG_INFO, GF_LOG_CODEC, ("[SVGDec] %gx%g drawn as %ux%u\n", pic.own_width, pic.own_height, width, height));

	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_WIDTH, &PROP_UINT(width));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_HEIGHT, &PROP_UINT(height));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_STRIDE, &PROP_UINT(width * 3));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_PIXFMT, &PROP_UINT(GF_PIXEL_RGB));

	dst_pck = gf_filter_pck_new_alloc(ctx->opid, width * height * 3, &output);
	if (!dst_pck)
	{
		free(pic.rgb);
		return GF_OUT_OF_MEM;
	}
	memcpy(output, pic.rgb, (size_t)width * height * 3);
	free(pic.rgb);

	gf_filter_pck_set_cts(dst_pck, 0);
	gf_filter_pck_set_sap(dst_pck, GF_FILTER_SAP_1);
	gf_filter_pck_send(dst_pck);

	gf_filter_pid_set_eos(ctx->opid);
	return GF_EOS;
}

static const char *lunasvgdec_probe_data(const u8 *data, u32 size, GF_FilterProbeScore *score)
{
	/* a root element named svg, within what a declaration, a DOCTYPE and a
	 * comment take */
	u32 i, end = size < 4096 ? size : 4096;
	for (i = 0; i < end && (data[i] == ' ' || data[i] == '\t' || data[i] == '\r' || data[i] == '\n' || data[i] == 0xEF || data[i] == 0xBB || data[i] == 0xBF); i++)
		;
	if (i >= end || data[i] != '<')
		return NULL;
	for (; i + 5 < end; i++)
		if (!memcmp(data + i, "<svg", 4) && (data[i + 4] <= ' ' || data[i + 4] == '>'))
		{
			*score = GF_FPROBE_SUPPORTED;
			return "image/svg+xml";
		}
	return NULL;
}

static const GF_FilterCapability SVGDecCaps[] =
	{
		CAP_UINT(GF_CAPS_INPUT, GF_PROP_PID_STREAM_TYPE, GF_STREAM_FILE),
		CAP_STRING(GF_CAPS_INPUT, GF_PROP_PID_FILE_EXT, "svg|svgz"),
		CAP_STRING(GF_CAPS_INPUT, GF_PROP_PID_MIME, "image/svg+xml|image/svg"),
		CAP_UINT(GF_CAPS_OUTPUT, GF_PROP_PID_STREAM_TYPE, GF_STREAM_VISUAL),
		CAP_UINT(GF_CAPS_OUTPUT, GF_PROP_PID_CODECID, GF_CODECID_RAW),
};

GF_FilterRegister SVGDecoderRegister = {
	.name = "lunasvgdec",
	GF_FS_SET_DESCRIPTION("SVG decoder")
		GF_FS_SET_HELP("This filter draws SVG and SVGZ drawings using lunasvg, with substitute fonts.")
			.private_size = sizeof(GF_LunaSVGCtx),
	SETCAPS(SVGDecCaps),
	.configure_pid = lunasvgdec_configure_pid,
	.process = lunasvgdec_process,
	.probe_data = lunasvgdec_probe_data,
};

const GF_FilterRegister *EMSCRIPTEN_KEEPALIVE lunasvgdec_register(GF_FilterSession *session)
{
	return &SVGDecoderRegister;
}

#include "filter_register.h"
__attribute__((constructor))
void register_lunasvgdec(void) {
    gf_filter_auto_register("lunasvgdec", lunasvgdec_register);
}
