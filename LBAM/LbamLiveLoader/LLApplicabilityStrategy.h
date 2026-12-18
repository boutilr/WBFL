///////////////////////////////////////////////////////////////////////
// LBAM Live Loader - Longitindal Bridge Analysis Model
// Copyright © 1999-2026  Washington State Department of Transportation
//                        Bridge and Structures Office
//
// This library is a part of the Washington Bridge Foundation Libraries
// and was developed as part of the Alternate Route Project
//
// This library is free software; you can redistribute it and/or modify it under
// the terms of the Alternate Route Library Open Source License as published by 
// the Washington State Department of Transportation, Bridge and Structures Office.
//
// This program is distributed in the hope that it will be useful, but is distributed 
// AS IS, WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY 
// or FITNESS FOR A PARTICULAR PURPOSE. See the Alternate Route Library Open Source 
// License for more details.
//
// You should have received a copy of the Alternate Route Library Open Source License 
// along with this program; if not, write to the Washington State Department of 
// Transportation, Bridge and Structures Office, P.O. Box  47340, 
// Olympia, WA 98503, USA or e-mail Bridge_Support@wsdot.wa.gov
///////////////////////////////////////////////////////////////////////

#pragma once
#include <stdexcept>


// class for determining applicable locations for live load response
enum ApplicabilityLoc {appNone=0, appRight=1, appLeft=2, appBoth=3}; // meant to be bitwise or'ed

class iLLApplicabilityStrategy
{
public:
   virtual bool IsReaction() const { return false; }
   virtual bool IsForce() const { return false; }
   virtual ApplicabilityLoc GetApplicability(PoiIDType poiId, BSTR stage,  
                                          VARIANT_BOOL isApplicable, LiveLoadApplicabilityType llapplicability, 
                                          ForceEffectType optimizedEffect, OptimizationType optimization) = 0;
};

//////////////////////////
// Forces
//////////////////////////
class ForceLLApplicabilityStrategy: public iLLApplicabilityStrategy
{
public:
   bool IsForce() const override { return true; }
   ForceLLApplicabilityStrategy(ILiveLoadNegativeMomentRegion* llnmr):
   m_LiveLoadNegativeMomentRegion(llnmr)
   {;}

   virtual ApplicabilityLoc GetApplicability(PoiIDType poiId, BSTR stage,  
                                          VARIANT_BOOL isApplicable, LiveLoadApplicabilityType llapplicability, 
                                          ForceEffectType optimizedEffect, OptimizationType optimization)
   {
      if (isApplicable==VARIANT_FALSE)
      {
         // placement is not applicable
         return appNone;
      }
      else if ((llapplicability==llaEntireStructure || llapplicability==llaMBE4PermitLane))
      {
         return appBoth;
      }
      else if ( llapplicability == llaNegMomentAndInteriorPierReaction )
      {
         if (optimizedEffect==fetMz && optimization==optMinimize)
            return appBoth;
      }
      else if (llapplicability==llaContraflexure || llapplicability==llaContraflexureMomentShearAndInteriorPierReaction)
      {
         const bool momentAndShear = llapplicability == llaContraflexureMomentShearAndInteriorPierReaction;
         if ((optimizedEffect==fetMz && optimization==optMinimize) ||
             (momentAndShear && optimizedEffect==fetFy))
         {
            InZoneType is_in_zone;
            HRESULT hr;
            if (momentAndShear)
            {
               // Use the same uniform-load contraflexure response as the
               // model's design distribution-factor boundaries.
               CComQIPtr<IContraflexureResponse> contraflexure(m_LiveLoadNegativeMomentRegion);
               if (!contraflexure) throw std::runtime_error("Moment/shear applicability requires contraflexure response");
               hr = contraflexure->get_IsPOIInContraflexureZone(poiId, stage, &is_in_zone);
            }
            else
               hr = m_LiveLoadNegativeMomentRegion->get_IsPOIInNegativeLiveLoadMomentZone(poiId, stage, &is_in_zone);
            PROCESS_HR(hr);

            if (is_in_zone==izInside)
               return appBoth;
            else if (is_in_zone==izLeftEdge)
               return appRight;
            else if (is_in_zone==izRightEdge)
               return appLeft;
         }
      }

      return appNone;
   }

private:
   ILiveLoadNegativeMomentRegion* m_LiveLoadNegativeMomentRegion;
};


//////////////////////////
// Deflections
//////////////////////////
class DeflectionLLApplicabilityStrategy: public iLLApplicabilityStrategy
{
public:
   DeflectionLLApplicabilityStrategy()
   {;}

   virtual ApplicabilityLoc GetApplicability(PoiIDType poiId, BSTR stage,  
                                          VARIANT_BOOL isApplicable, LiveLoadApplicabilityType llapplicability, 
                                          ForceEffectType optimizedEffect, OptimizationType optimization)
   {
      if (isApplicable==VARIANT_FALSE)
      {
         // placement is not applicable
         return appNone;
      }
      else if ((llapplicability==llaEntireStructure || llapplicability==llaMBE4PermitLane))
      {
         return appBoth;
      }
      else
         return appNone;
   }

};


//////////////////////////
// Reactions
//////////////////////////
class ReactionLLApplicabilityStrategy: public iLLApplicabilityStrategy
{
public:
   bool IsReaction() const override { return true; }
   ReactionLLApplicabilityStrategy(ISupportLocations* supportlocs):
   m_SupportLocations(supportlocs)
   {;}

   virtual ApplicabilityLoc GetApplicability(SupportIDType supportId, BSTR stage,  
                                          VARIANT_BOOL isApplicable, LiveLoadApplicabilityType llapplicability, 
                                          ForceEffectType optimizedEffect, OptimizationType optimization)
   {
      if (isApplicable==VARIANT_FALSE)
      {
         // placement is not applicable
         return appNone;
      }
      else if ((llapplicability==llaEntireStructure || llapplicability==llaMBE4PermitLane))
      {
         return appBoth;
      }
      else if ( llapplicability == llaNegMomentAndInteriorPierReaction || llapplicability==llaContraflexure ||
                llapplicability==llaContraflexureMomentShearAndInteriorPierReaction)
      {
         // only applicable for interior supports
         HRESULT hr;
         VARIANT_BOOL isInteriorSupport;
         hr = m_SupportLocations->IsInteriorSupport(supportId, &isInteriorSupport);
         if (isInteriorSupport == VARIANT_TRUE && optimization == optMaximize )
         {
            return appBoth;
         }
      }

      return appNone;
   }

private:
   ISupportLocations* m_SupportLocations;
};


//////////////////////////
// Support Deflections
//////////////////////////
// Inherits all behavior from DeflectionLLApplicabilityStrategy
class SupportDeflectionLLApplicabilityStrategy: public DeflectionLLApplicabilityStrategy
{
public:
   SupportDeflectionLLApplicabilityStrategy()
   {;}
};

