/**************************************************************************/
/*  test_native_material_uv_mapping.cpp                                             */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "tests/test_macros.h"

TEST_FORCE_LINK(test_native_material_uv_mapping)

#ifndef _3D_DISABLED
#include "scene/resources/material.h"

namespace TestNativeMaterialUVMapping {

TEST_CASE("[SceneTree] [NativeMaterialUV] Default mappings and independent slots") {
	Ref<StandardMaterial3D> mat;
	mat.instantiate();
	for (int i = 0; i < BaseMaterial3D::TEXTURE_MAX; i++) {
		auto slot = BaseMaterial3D::TextureParam(i);
		CHECK(mat->get_texture_uv_channel(slot) == BaseMaterial3D::TEXTURE_UV_INHERIT);
		CHECK(mat->get_texture_uv_scale(slot) == Vector2(1, 1));
		CHECK(mat->get_texture_uv_offset(slot) == Vector2());
		CHECK(mat->get_texture_uv_rotation(slot) == 0.0f);
		CHECK(mat->get_texture_sampler_filter(slot) == -1);
		CHECK(mat->get_texture_sampler_repeat(slot) == -1);
	}
	mat->set_texture_uv_channel(BaseMaterial3D::TEXTURE_NORMAL, BaseMaterial3D::TEXTURE_UV_2);
	mat->set_texture_uv_scale(BaseMaterial3D::TEXTURE_NORMAL, Vector2(2, -3));
	mat->set_texture_uv_offset(BaseMaterial3D::TEXTURE_NORMAL, Vector2(0.25, 0.5));
	mat->set_texture_uv_rotation(BaseMaterial3D::TEXTURE_NORMAL, 0.5f);
	CHECK(mat->get_texture_uv_channel(BaseMaterial3D::TEXTURE_ALBEDO) == BaseMaterial3D::TEXTURE_UV_INHERIT);
	CHECK(mat->get_texture_uv_channel(BaseMaterial3D::TEXTURE_NORMAL) == BaseMaterial3D::TEXTURE_UV_2);
	CHECK(mat->get_texture_uv_scale(BaseMaterial3D::TEXTURE_NORMAL) == Vector2(2, -3));
	CHECK(mat->get_texture_uv_offset(BaseMaterial3D::TEXTURE_NORMAL) == Vector2(0.25, 0.5));
	CHECK(mat->get_texture_uv_rotation(BaseMaterial3D::TEXTURE_NORMAL) == 0.5f);
	mat->set_texture_sampler_filter(BaseMaterial3D::TEXTURE_NORMAL, BaseMaterial3D::TEXTURE_FILTER_NEAREST);
	mat->set_texture_sampler_repeat(BaseMaterial3D::TEXTURE_NORMAL, 0);
	Ref<StandardMaterial3D> copy = mat->duplicate();
	REQUIRE(copy.is_valid());
	CHECK(copy->get_texture_uv_channel(BaseMaterial3D::TEXTURE_NORMAL) == BaseMaterial3D::TEXTURE_UV_2);
	CHECK(copy->get_texture_uv_scale(BaseMaterial3D::TEXTURE_NORMAL) == Vector2(2, -3));
	CHECK(copy->get_texture_uv_offset(BaseMaterial3D::TEXTURE_NORMAL) == Vector2(0.25, 0.5));
	CHECK(copy->get_texture_uv_rotation(BaseMaterial3D::TEXTURE_NORMAL) == 0.5f);
	CHECK(copy->get_texture_sampler_filter(BaseMaterial3D::TEXTURE_NORMAL) == BaseMaterial3D::TEXTURE_FILTER_NEAREST);
	CHECK(copy->get_texture_sampler_repeat(BaseMaterial3D::TEXTURE_NORMAL) == 0);
}

TEST_CASE("[SceneTree] [NativeMaterialUV] Packed ORM and inherited material state") {
	Ref<ORMMaterial3D> mat;
	mat.instantiate();
	mat->set_texture_uv_channel(BaseMaterial3D::TEXTURE_ORM, BaseMaterial3D::TEXTURE_UV_2);
	mat->set_texture_uv_scale(BaseMaterial3D::TEXTURE_ORM, Vector2(8, 4));
	mat->set_texture_sampler_repeat(BaseMaterial3D::TEXTURE_ORM, 1);
	CHECK(mat->get_texture_uv_channel(BaseMaterial3D::TEXTURE_ORM) == BaseMaterial3D::TEXTURE_UV_2);
	CHECK(mat->get_texture_uv_scale(BaseMaterial3D::TEXTURE_ORM) == Vector2(8, 4));
	CHECK(mat->get_texture_sampler_repeat(BaseMaterial3D::TEXTURE_ORM) == 1);
	CHECK(mat->get_texture_uv_channel(BaseMaterial3D::TEXTURE_ALBEDO) == BaseMaterial3D::TEXTURE_UV_INHERIT);
	mat->set_texture_uv_channel(BaseMaterial3D::TEXTURE_ORM, BaseMaterial3D::TEXTURE_UV_INHERIT);
	CHECK(mat->get_texture_uv_scale(BaseMaterial3D::TEXTURE_ORM) == Vector2(8, 4));
}

} // namespace TestNativeMaterialUVMapping
#endif
